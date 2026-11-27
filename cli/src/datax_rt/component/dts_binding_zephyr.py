# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Zephyr DTS binding → ParameterDefinition converter."""

from __future__ import annotations

__all__ = ["translate_dts_to_parameters"]

from dataclasses import dataclass
from pathlib import Path
from typing import Any, Protocol, Self, runtime_checkable

from datax_rt.schemas.v1.component.parameters import (
    ArrayValidation,
    BoolParamModel,
    IntParamModel,
    ParameterDefinition,
    StringArrayParamModel,
    StringParamModel,
    UintArrayParamModel,
)


@dataclass(frozen=True)
class _DtsPropertyContext:
    name: str
    dts_type: str
    description: str | None
    required: bool
    default: Any
    enum: list[Any] | None

    @classmethod
    def from_raw(cls, dts_key: str, prop: dict[str, Any]) -> Self:
        return cls(
            name=dts_key,
            dts_type=prop["type"],
            description=prop.get("description"),
            required=bool(prop.get("required", False)),
            default=prop.get("default"),
            enum=prop.get("enum"),
        )


@runtime_checkable
class _DtsTypeConverter(Protocol):
    dts_type: str

    def convert(self, ctx: _DtsPropertyContext) -> ParameterDefinition: ...


class _IntConverter:
    dts_type = "int"

    def convert(self, ctx: _DtsPropertyContext) -> IntParamModel:
        return IntParamModel(
            type="int",
            id=ctx.name,
            description=ctx.description,
            required=ctx.required,
            default=ctx.default,
        )


class _StringConverter:
    dts_type = "string"

    def convert(self, ctx: _DtsPropertyContext) -> StringParamModel:
        enum = [str(v) for v in ctx.enum] if ctx.enum is not None else None
        default = str(ctx.default) if ctx.default is not None and ctx.enum else ctx.default
        return StringParamModel(
            type="string",
            id=ctx.name,
            description=ctx.description,
            required=ctx.required,
            enum=enum,
            default=default,
        )


class _BoolConverter:
    dts_type = "boolean"

    def convert(self, ctx: _DtsPropertyContext) -> BoolParamModel:
        return BoolParamModel(
            type="bool",
            id=ctx.name,
            description=ctx.description,
            required=ctx.required,
            default=bool(ctx.default) if ctx.default is not None else None,
        )


class _ArrayConverter:
    dts_type = "array"

    def convert(self, ctx: _DtsPropertyContext) -> UintArrayParamModel:
        return UintArrayParamModel(
            type="uint_array",
            id=ctx.name,
            description=ctx.description,
            required=ctx.required,
            default=ctx.default,
        )


class _StringArrayConverter:
    dts_type = "string-array"

    def convert(self, ctx: _DtsPropertyContext) -> StringArrayParamModel:
        validation: ArrayValidation[str] | None = None
        if ctx.enum is not None:
            validation = ArrayValidation[str].model_validate(
                {"element-one-of": [str(v) for v in ctx.enum]}
            )
        return StringArrayParamModel(
            type="string_array",
            id=ctx.name,
            description=ctx.description,
            required=ctx.required,
            validation=validation,
            default=ctx.default,
        )


_CONVERTERS: tuple[_DtsTypeConverter, ...] = (
    _IntConverter(),
    _StringConverter(),
    _BoolConverter(),
    _ArrayConverter(),
    _StringArrayConverter(),
)

_CONVERTER_MAP: dict[str, _DtsTypeConverter] = {c.dts_type: c for c in _CONVERTERS}


def translate_dts_to_parameters(
    raw: dict[str, Any],
    source: Path | str = "<dts_binding>",
) -> list[ParameterDefinition]:
    """Translate the ``properties:`` section of a Zephyr DTS binding into.

    ``ParameterDefinition`` objects.
    """
    properties: dict[str, Any] = raw.get("properties", {})
    params: list[ParameterDefinition] = []
    for dts_key, prop in properties.items():
        if dts_key == "node-id":
            continue  # injected by codegen; not a user parameter
        if not isinstance(prop, dict) or "type" not in prop:
            continue
        ctx = _DtsPropertyContext.from_raw(dts_key, prop)
        converter = _CONVERTER_MAP.get(ctx.dts_type)
        if converter is None:
            supported = ", ".join(sorted(_CONVERTER_MAP))
            raise ValueError(
                f"Unknown DTS property type '{ctx.dts_type}' for property '{ctx.name}' "
                f"in {source}. Supported: {supported}."
            )
        params.append(converter.convert(ctx))
    return params
