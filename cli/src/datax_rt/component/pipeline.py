# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component schema transforms."""

from __future__ import annotations

__all__ = ["expand_aliases", "run_pipeline"]

from pathlib import Path
from typing import Any

from datax_rt.component._types import ComponentPass
from datax_rt.component.includes import include_parameters
from datax_rt.schemas.v1.component.model import ComponentModel


def absolute_include_paths(
    model: ComponentModel,
    /,
    *,
    ctx: dict[str, Any],
) -> list[ComponentModel]:
    source_path: Path | None = ctx.get("source_path")
    if source_path is None or not model.include:
        return [model]
    resolved = [
        entry
        if Path(entry.path).is_absolute()
        else entry.model_copy(update={"path": str((source_path.parent / entry.path).resolve())})
        for entry in model.include
    ]
    return [model.model_copy(update={"include": resolved})]


def expand_aliases(model: ComponentModel, /, *, ctx: dict[str, Any]) -> list[ComponentModel]:  # noqa: ARG001
    """Expand template.aliases into fully-resolved ComponentModel instances.

    The base model is never emitted. Each derived model carries the single alias
    entry that produced it, keeping the binding co-located with the descriptor.
    Non-template components pass through unchanged as a single-element list.
    """
    if model.template is None or model.template.aliases is None:
        return [model]

    def _replace_values(value: Any, args: dict[str, str]) -> Any:  # noqa: ANN401
        if isinstance(value, str):
            for k, v in args.items():
                value = value.replace(k, v)
            return value
        if isinstance(value, list):
            return [_replace_values(item, args) for item in value]
        if isinstance(value, dict):
            return {k: _replace_values(v, args) for k, v in value.items()}
        return value

    result: list[ComponentModel] = []
    for alias_id, args in model.template.aliases.items():
        arg_map = {k: str(v) for k, v in args.items()}
        data: dict[str, Any] = _replace_values(
            model.model_dump(mode="json", by_alias=True), arg_map
        )
        data["template"]["arguments"] = list(model.template.arguments)
        data["template"]["aliases"] = {alias_id: arg_map}
        result.append(ComponentModel.model_validate(data))
    return result


PIPELINE: list[ComponentPass] = [
    absolute_include_paths,
    include_parameters,
    expand_aliases,
]


def run_pipeline(
    model: ComponentModel,
    ctx: dict[str, Any],
    passes: list[ComponentPass] = PIPELINE,
) -> list[ComponentModel]:
    """Apply the schema transform pipeline to a ComponentModel."""
    models = [model]
    for p in passes:
        models = [out for m in models for out in p(m, ctx=ctx)]
    return models
