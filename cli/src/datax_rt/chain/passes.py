# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Chain validation passes."""

from __future__ import annotations

__all__ = [
    "check_compatibility",
    "check_dataflow",
    "check_topology",
    "inject_chain_parameters",
    "inject_component_defaults",
    "inject_target_defaults",
    "resolve_external_paths",
    "resolve_iio_config",
    "resolve_node_id",
    "validate_parameters",
    "validate_target_format",
    "validate_targets",
]

import logging
from pathlib import Path
from typing import Any

from datax_rt.component.registry import ComponentRegistry
from datax_rt.component.validation import ComponentRules
from datax_rt.core import ComponentRole, DType, InvalidTargetError
from datax_rt.core.models import parse_target_parts
from datax_rt.schemas.v1.chain import SignalChainModel

from ._types import ChainValidationError
from .check_compatibility import check_compatibility

logger = logging.getLogger(__name__)

_EXTERNAL_COMPONENT_ID = "external"


def _declared_param_ids(registry: ComponentRegistry, component_id: str) -> set[str]:
    descriptor = registry[component_id]
    if descriptor.parameters is None or descriptor.parameters.definitions is None:
        return set()
    return {p.id for p in descriptor.parameters.definitions}


def inject_component_defaults(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Inject component-declared parameter defaults into node parameters."""
    registry: ComponentRegistry = ctx["registry"]
    updated_chains = []
    changed = False
    for chain in model.chains:
        updated_nodes = []
        for node in chain.nodes:
            descriptor = registry.get(node.id)
            if (
                descriptor is None
                or descriptor.parameters is None
                or descriptor.parameters.definitions is None
            ):
                updated_nodes.append(node)
                continue
            defaults = {
                p.id: p.default for p in descriptor.parameters.definitions if p.default is not None
            }
            if not defaults:
                updated_nodes.append(node)
                continue
            merged = {**defaults, **(node.parameters or {})}
            if merged == (node.parameters or {}):
                updated_nodes.append(node)
                continue
            updated_nodes.append(node.model_copy(update={"parameters": merged}))
            changed = True
        updated_chains.append(chain.model_copy(update={"nodes": updated_nodes}))
    if not changed:
        return model
    return model.model_copy(update={"chains": updated_chains})


def inject_chain_parameters(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Merge chain-level parameters into each node's parameters dict."""
    registry: ComponentRegistry = ctx["registry"]
    updated_chains = []
    changed = False
    for chain in model.chains:
        if not chain.parameters:
            updated_chains.append(chain)
            continue
        updated_nodes = []
        for node in chain.nodes:
            declared = _declared_param_ids(registry, node.id)
            applicable = {k: v for k, v in chain.parameters.items() if k in declared}
            if not applicable:
                updated_nodes.append(node)
                continue
            merged = {**applicable, **(node.parameters or {})}
            updated_nodes.append(node.model_copy(update={"parameters": merged}))
        updated_chains.append(chain.model_copy(update={"nodes": updated_nodes}))
        changed = True
    if not changed:
        return model
    return model.model_copy(update={"chains": updated_chains})


def inject_target_defaults(model: SignalChainModel, /, **_: Any) -> SignalChainModel:  # noqa: ANN401
    """Inject default target values from chain to nodes, if not already set."""
    updated_chains = []
    changed = False
    for chain in model.chains:
        if chain.target is None:
            updated_chains.append(chain)
            continue
        updated_nodes = []
        for node in chain.nodes:
            if node.target is not None:
                updated_nodes.append(node)
                continue
            updated_nodes.append(node.model_copy(update={"target": chain.target}))
        updated_chains.append(chain.model_copy(update={"nodes": updated_nodes}))
        changed = True
    if not changed:
        return model
    return model.model_copy(update={"chains": updated_chains})


def resolve_external_paths(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Resolve `external` node sources/headers parameters relative to the chain YAML directory."""
    yaml_dir_val = ctx.get("yaml_dir")
    yaml_dir = Path(yaml_dir_val) if yaml_dir_val is not None else None

    updated_chains = []
    for chain in model.chains:
        updated_nodes = []
        for node in chain.nodes:
            if node.id != _EXTERNAL_COMPONENT_ID or not node.parameters:
                updated_nodes.append(node)
                continue

            params = dict(node.parameters)
            for key in ("sources", "headers"):
                entries = params.get(key)
                if not isinstance(entries, list):
                    continue
                resolved = []
                for entry in entries:
                    if not isinstance(entry, str):
                        resolved.append(entry)
                        continue
                    path = Path(entry)
                    anchor_and_resolve = yaml_dir is not None or path.is_absolute()
                    if anchor_and_resolve:
                        value = str((yaml_dir / path if yaml_dir else path).resolve())
                    else:
                        value = entry
                    if not Path(value).is_file():
                        logger.warning("External algorithm source not found: %s", value)
                    resolved.append(value)
                params[key] = resolved

            updated_nodes.append(node.model_copy(update={"parameters": params}))

        updated_chains.append(chain.model_copy(update={"nodes": updated_nodes}))

    return model.model_copy(update={"chains": updated_chains})


def validate_targets(model: SignalChainModel, /, **_: Any) -> SignalChainModel:  # noqa: ANN401
    """Raise ChainValidationError for any node with no effective target."""
    errors: list[str] = [
        f"[{chain.id}/{node.id}] No target assigned (neither node nor chain level)."
        for chain in model.chains
        for node in chain.nodes
        if node.target is None and chain.target is None
    ]
    if errors:
        raise ChainValidationError(errors)
    return model


_TARGET_HINT = "; for example 'apard32690/max32690/m4'"


def validate_target_format(model: SignalChainModel, /, **_: Any) -> SignalChainModel:  # noqa: ANN401
    """Reject malformed target strings."""
    errors: list[str] = []
    for target_model in model.targets:
        try:
            parse_target_parts(target_model.target)
        except InvalidTargetError as exc:
            errors.append(f"[target {target_model.id}] {exc}{_TARGET_HINT}")
    if errors:
        raise ChainValidationError(errors)
    return model


def resolve_node_id(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Verify every node.id resolves to a registered component."""
    registry: ComponentRegistry = ctx["registry"]
    errors: list[str] = []
    for chain in model.chains:
        for node in chain.nodes:
            if node.id not in registry:
                suggestions = registry.suggest(node.id)
                msg = f"[{chain.id}/{node.id}] Unknown component type '{node.id}'"
                if suggestions:
                    msg += f". Did you mean: {', '.join(suggestions)}?"
                errors.append(msg)
    if errors:
        raise ChainValidationError(errors)
    return model


def validate_parameters(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Validate node parameters against component specs."""
    from pydantic import ValidationError

    registry: ComponentRegistry = ctx["registry"]
    errors: list[str] = []

    for chain in model.chains:
        for node in chain.nodes:
            if node.id not in registry:
                continue

            declared = _declared_param_ids(registry, node.id)
            node_params = node.parameters or {}

            for key in node_params:
                if key not in declared:
                    logger.warning(
                        "[%s/%s] Parameter '%s' is not declared by component '%s'",
                        chain.id,
                        node.id,
                        key,
                        node.id,
                    )

            try:
                ComponentRules(registry[node.id]).validate(
                    {k: v for k, v in node_params.items() if k in declared}
                )
            except ValidationError as exc:
                for err in exc.errors():
                    loc = ".".join(str(x) for x in err["loc"]) if err["loc"] else ""
                    msg = f"[{chain.id}/{node.id}]"
                    if loc:
                        msg += f" '{loc}'"
                    msg += f": {err['msg']}"
                    errors.append(msg)

    if errors:
        raise ChainValidationError(errors)
    return model


def check_topology(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Warn on source-process-sink ordering violations."""
    registry: ComponentRegistry = ctx["registry"]

    for chain in model.chains:
        seen_non_source = False
        seen_sink = False

        for node in chain.nodes:
            descriptor = registry.get(node.id)
            if descriptor is None:
                continue

            role = descriptor.role

            if seen_sink:
                logger.warning(
                    "[%s/%s] Node appears after a sink (role: %s)",
                    chain.id,
                    node.id,
                    role.value,
                )
            elif role == ComponentRole.SOURCE and seen_non_source:
                logger.warning(
                    "[%s/%s] Source node appears after a non-source node",
                    chain.id,
                    node.id,
                )

            match role:
                case ComponentRole.SINK:
                    seen_sink = True
                case ComponentRole.PROCESS:
                    seen_non_source = True
                case ComponentRole.SOURCE | ComponentRole.ANY:
                    pass

    return model


def check_dataflow(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Propagate dtype through chain, warn on incompatible connections."""
    registry: ComponentRegistry = ctx["registry"]

    for chain in model.chains:
        upstream_dtype: DType | None = None

        for node in chain.nodes:
            descriptor = registry.get(node.id)
            if descriptor is None:
                continue

            if descriptor.dataflow is None:
                continue

            if (
                descriptor.dataflow.input
                and upstream_dtype is not None
                and not upstream_dtype.is_compatible_with(descriptor.dataflow.input)
            ):
                logger.warning(
                    "[%s/%s] dtype mismatch: upstream produces '%s' but '%s' accepts %s",
                    chain.id,
                    node.id,
                    upstream_dtype.value,
                    node.id,
                    descriptor.dataflow.input,
                )

            if descriptor.dataflow.output is not None:
                outputs = descriptor.dataflow.output
                if len(outputs) == 1:
                    try:
                        upstream_dtype = DType(outputs[0])
                    except ValueError:
                        upstream_dtype = None
                else:
                    upstream_dtype = None

    return model


_IIO_SINK_COMPONENT_ID = "iio-sink"

# CMake modules that make up the IIO family. A node declaring any of these as its
# cmake-module enables IIO support for its target, mirroring the register_module()
# names in lib/modules/CMakeLists.txt (the aggregate 'iio' plus its sub-modules).
_IIO_CMAKE_MODULES = frozenset({"iio", "iio_core", "iio_source", "iio_sink"})


def _target_has_iio_node(
    target_id: str, model: SignalChainModel, registry: ComponentRegistry
) -> bool:
    """Return True if any chain node assigned to *target_id* uses an IIO cmake-module."""
    for chain in model.chains:
        for node in chain.nodes:
            effective_target = node.target or chain.target
            if effective_target != target_id:
                continue
            descriptor = registry.get(node.id)
            if descriptor is None or descriptor.build is None:
                continue
            if descriptor.build.cmake_module in _IIO_CMAKE_MODULES:
                return True
    return False


def resolve_iio_config(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Detect and resolve IIO configuration for targets.

    For each target: if iio is already set (explicit ``iio: true`` in YAML), resolve
    the sink metadata from the registry. If not set, scan chains for any node assigned
    to that target with ``cmake-module: "iio"`` and, if found, enable and resolve IIO.
    """
    from datax_rt.schemas.v1.chain.iio import IioModel

    registry: ComponentRegistry = ctx["registry"]
    updated_targets = []
    changed = False

    for target in model.targets:
        iio = target.iio

        if iio is None:
            if _target_has_iio_node(target.id, model, registry):
                iio = IioModel()
            else:
                updated_targets.append(target)
                continue

        if iio.sink_class_name is not None:
            updated_targets.append(target)
            continue

        descriptor = registry.get(_IIO_SINK_COMPONENT_ID)
        if descriptor is None or descriptor.build is None:
            logger.warning(
                "Target '%s' has iio enabled but component '%s' is not registered; "
                "IIO sink metadata will not be resolved.",
                target.id,
                _IIO_SINK_COMPONENT_ID,
            )
            updated_targets.append(target.model_copy(update={"iio": iio}))
            changed = True
            continue

        build = descriptor.build
        defaults: dict[str, Any] = {}
        if descriptor.parameters is not None and descriptor.parameters.definitions is not None:
            defaults = {
                p.id: p.default for p in descriptor.parameters.definitions if p.default is not None
            }
        parameters = {**defaults, **(iio.parameters or {})}
        resolved_iio = iio.model_copy(
            update={
                "sink_class_name": build.class_name,
                "sink_header": build.header,
                "sink_cmake_module": build.cmake_module,
                "parameters": parameters or None,
            }
        )
        updated_targets.append(target.model_copy(update={"iio": resolved_iio}))
        changed = True

    if not changed:
        return model
    return model.model_copy(update={"targets": updated_targets})
