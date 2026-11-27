# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component parameter-include resolution."""

from __future__ import annotations

from typing import Any

from datax_rt.component._types import ComponentPass

__all__ = ["include_parameters"]

from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

from datax_rt.schemas.v1.component.include import IncludeFormat, ParametersIncludeModel
from datax_rt.schemas.v1.component.model import ComponentModel, DtsBindingInfo
from datax_rt.schemas.v1.component.parameters import ParameterDefinition, ParametersModel


@dataclass(frozen=True)
class _IncludedContent:
    parameters: list[ParameterDefinition]
    nested_includes: list[ParametersIncludeModel] = field(default_factory=list)
    compatible: str | None = None


def _resolve_component(path: Path) -> _IncludedContent:
    from datax_rt.yaml import load_yaml

    raw = load_yaml(path)
    m = ComponentModel.model_validate(raw, context={"source_path": path})
    params = (m.parameters.definitions or []) if m.parameters else []
    return _IncludedContent(parameters=params, nested_includes=m.include or [])


def _resolve_dts_binding(path: Path) -> _IncludedContent:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.yaml import load_yaml

    raw = load_yaml(path)
    params = translate_dts_to_parameters(raw, path)
    compatible: str | None = raw.get("compatible")
    return _IncludedContent(parameters=params, compatible=compatible)


_RESOLVERS: dict[IncludeFormat, Callable[[Path], _IncludedContent]] = {
    IncludeFormat.COMPONENT: _resolve_component,
    IncludeFormat.DTS_BINDING_ZEPHYR: _resolve_dts_binding,
}


# ---------------------------------------------------------------------------
# Algorithm class
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class ParameterIncludeTransform(ComponentPass):
    """Encapsulates the parameter-include resolution algorithm.

    Instantiate with a custom *resolvers* mapping to override format handling.
    The default instance is exposed as :data:`include_parameters`.
    """

    resolvers: dict[IncludeFormat, Callable[[Path], _IncludedContent]] = field(
        default_factory=lambda: dict(_RESOLVERS)
    )

    def __call__(self, model: ComponentModel, /, *, ctx: dict[str, Any]) -> list[ComponentModel]:  # noqa: ARG002
        """Merge parameters from included files into *model*."""
        if not model.include:
            return [model]

        merged, dts_bindings = self._collect(model.include, frozenset())
        local = (model.parameters.definitions or []) if model.parameters else []

        included_ids = {p.id for p in merged}
        for p in local:
            if p.id in included_ids:
                raise ValueError(
                    f"Local parameter '{p.id}' conflicts with an included parameter — "
                    "each parameter id must be unique across all sources"
                )

        final = [*merged, *local]
        if model.parameters is not None:
            new_params = model.parameters.model_copy(update={"definitions": final or None})
        else:
            new_params = ParametersModel(definitions=final or None)
        return [
            model.model_copy(
                update={
                    "parameters": new_params,
                    "include": None,
                    "dts_bindings": dts_bindings,
                }
            )
        ]

    @staticmethod
    def _filter_params(
        params: list[ParameterDefinition],
        allow_list: list[str] | None,
        block_list: list[str] | None,
    ) -> list[ParameterDefinition]:
        if allow_list is not None:
            allowed = set(allow_list)
            return [p for p in params if p.id in allowed]
        if block_list is not None:
            blocked = set(block_list)
            return [p for p in params if p.id not in blocked]
        return params

    def _collect(
        self,
        includes: list[ParametersIncludeModel],
        visited: frozenset[Path],
    ) -> tuple[list[ParameterDefinition], list[DtsBindingInfo]]:
        merged: list[ParameterDefinition] = []
        dts_bindings: list[DtsBindingInfo] = []
        seen_ids: set[str] = set()

        for entry in includes:
            path = Path(entry.path)
            if path in visited:
                raise ValueError(f"Circular include detected: {path}")

            resolver = self.resolvers.get(entry.format)
            if resolver is None:
                raise ValueError(f"Unsupported include format: {entry.format!r}")

            content = resolver(path)

            if content.compatible is not None:
                dts_bindings.append(
                    DtsBindingInfo(compatible=content.compatible, source_path=str(path))
                )

            params = content.parameters
            if content.nested_includes:
                resolved_nested = [
                    e.model_copy(update={"path": str((path.parent / e.path).resolve())})
                    for e in content.nested_includes
                ]
                nested_params, nested_bindings = self._collect(resolved_nested, visited | {path})
                params = [*nested_params, *params]
                dts_bindings.extend(nested_bindings)

            for p in self._filter_params(params, entry.allow_list, entry.block_list):
                if p.id in seen_ids:
                    raise ValueError(
                        f"Parameter '{p.id}' is defined in multiple included sources — "
                        "each parameter id must be unique across all includes"
                    )
                seen_ids.add(p.id)
                merged.append(p)

        return merged, dts_bindings


# ---------------------------------------------------------------------------
# Public API
# ---------------------------------------------------------------------------

include_parameters: ComponentPass = ParameterIncludeTransform()
