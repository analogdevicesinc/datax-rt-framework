# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Compatibility validation pass for signal chains."""

from __future__ import annotations

from pathlib import Path
from typing import Any

from datax_rt.component.registry import ComponentRegistry
from datax_rt.core import TargetNotFoundError, validate_board
from datax_rt.core.cmake_module_resolution import resolve_cmake_modules
from datax_rt.core.compatibility import check_component_compat
from datax_rt.core.compatibility_resolution import resolve_compatibility
from datax_rt.core.models import CMakeModuleRegistration, CompatRules, DXRTTarget
from datax_rt.core.target_resolution import resolve_target
from datax_rt.schemas.v1.chain import SignalChainModel

from ._types import ChainValidationError


def _resolve_target_full(
    target_string: str,
    target_roots: list[Path],
    framework_target_root: Path | None = None,
) -> tuple[DXRTTarget, CompatRules] | None:
    """Resolve target geometry and compatibility rules for a target string.

    Returns None if the target's SoC is under none of *target_roots*: a package this run cannot
    see may provide it, and the build still resolves and checks it.

    Raises:
        ValueError: The target cannot be resolved for any other reason, such as an ambiguous SoC
            provider, a malformed ``soc.yaml`` or ``board.yaml``, or an unknown board or
            subsystem.
    """
    try:
        dxrt_target = resolve_target(target_string, target_roots)
    except TargetNotFoundError:
        return None
    validate_board(dxrt_target)
    compat = resolve_compatibility(dxrt_target, framework_target_root=framework_target_root)
    return dxrt_target, compat


def _resolve_all_targets(
    model: SignalChainModel,
    target_roots: list[Path],
    framework_target_root: Path | None = None,
) -> dict[str, tuple[DXRTTarget, CompatRules]]:
    """Resolve target geometry and compat rules for all declared targets.

    Raises:
        ChainValidationError: A target cannot be resolved (other than its SoC being under none of
            the roots), because silently skipping its compatibility check would hide the error
            until the build.
    """
    resolved: dict[str, tuple[DXRTTarget, CompatRules]] = {}
    errors: list[str] = []
    for target_model in model.targets:
        try:
            result = _resolve_target_full(target_model.target, target_roots, framework_target_root)
        except (ValueError, FileNotFoundError) as exc:
            errors.append(f"[target {target_model.id}] {exc}")
            continue
        if result is not None:
            resolved[target_model.id] = result
    if errors:
        raise ChainValidationError(errors)
    return resolved


def _resolve_module_registry(
    settings: Any,  # noqa: ANN401
) -> dict[str, CMakeModuleRegistration]:
    """Build a lookup of cmake module name -> registration from framework module roots."""
    module_roots = settings.module_roots

    if not module_roots:
        return {}

    existing_roots = [r for r in module_roots if r.is_dir() and (r / "CMakeLists.txt").is_file()]
    if not existing_roots:
        return {}

    registrations = resolve_cmake_modules(existing_roots)
    return {reg.module_id: reg for reg in registrations}


def _check_target_compatibility(
    chain_id: str,
    node_id: str,
    target_id: str | None,
    resolved: dict[str, tuple[DXRTTarget, CompatRules]],
    registry: ComponentRegistry,
) -> str | None:
    """Return a target compatibility error for a node, if any."""
    if target_id is None or target_id not in resolved:
        return None

    dxrt_target, compat = resolved[target_id]
    component_ids = [node_id]
    descriptor = registry.get(node_id)
    if descriptor is not None and descriptor.build is not None and descriptor.build.cmake_module:
        component_ids.append(descriptor.build.cmake_module.removeprefix("dxrt::"))
    for component_id in component_ids:
        verdict = check_component_compat(component_id, dxrt_target.subsystem_forms, compat)
        if not verdict.compatible:
            return f"[{chain_id}/{node_id}] {verdict.reason}"

    return None


def _check_module_compatibility(
    chain_id: str,
    node_id: str,
    target_id: str | None,
    model: SignalChainModel,
    registry: ComponentRegistry,
    resolved: dict[str, tuple[DXRTTarget, CompatRules]],
    module_registry: dict[str, CMakeModuleRegistration],
) -> list[str]:
    """Return any CMake module compatibility errors for a node."""
    descriptor = registry.get(node_id)
    if descriptor is None or descriptor.build is None:
        return []

    cmake_module = descriptor.build.cmake_module
    if cmake_module is None:
        return []

    reg = module_registry.get(cmake_module.removeprefix("dxrt::"))
    if reg is None:
        return []

    target_model = next((t for t in model.targets if t.id == target_id), None)
    effective_platform = (
        str(target_model.platform)
        if target_model and target_model.platform
        else str(model.platform)
    )

    errors: list[str] = []
    if reg.requires_platform and effective_platform not in reg.requires_platform:
        errors.append(
            f"[{chain_id}/{node_id}] module '{cmake_module}' requires "
            f"platform {list(reg.requires_platform)}, "
            f"but target platform is '{effective_platform}'"
        )

    if reg.compatibility_arch and target_id is not None and target_id in resolved:
        dxrt_target, _ = resolved[target_id]
        if dxrt_target.arch not in reg.compatibility_arch:
            errors.append(
                f"[{chain_id}/{node_id}] module '{cmake_module}' requires "
                f"arch {list(reg.compatibility_arch)}, "
                f"but target '{dxrt_target.target}' has arch '{dxrt_target.arch}'"
            )

    return errors


def check_compatibility(model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
    """Reject nodes whose components are incompatible with their assigned target.

    Checks:
      1. Board/family-level exclusions/restrictions from SOC YAML.
      2. CMake module-level ``REQUIRES_PLATFORM`` and ``COMPATIBILITY_ARCH``
         constraints from ``register_module()`` declarations.
    """
    from datax_rt.settings import get_settings

    registry: ComponentRegistry = ctx["registry"]
    settings = get_settings()
    target_roots = settings.target_descriptor_roots

    resolved: dict[str, tuple[DXRTTarget, CompatRules]] = {}
    if target_roots:
        resolved = _resolve_all_targets(model, target_roots, settings.framework_targets_dir)

    module_registry = _resolve_module_registry(settings)

    errors: list[str] = []
    for chain in model.chains:
        for node in chain.nodes:
            target_id = node.target or chain.target
            target_error = _check_target_compatibility(
                chain.id, node.id, target_id, resolved, registry
            )
            if target_error is not None:
                errors.append(target_error)
                continue

            errors.extend(
                _check_module_compatibility(
                    chain.id,
                    node.id,
                    target_id,
                    model,
                    registry,
                    resolved,
                    module_registry,
                )
            )

    if errors:
        raise ChainValidationError(errors)
    return model
