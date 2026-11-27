# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Shared Pydantic base model for all datax-rt schema models."""

from __future__ import annotations

from typing import Annotated, Any

from pydantic import BaseModel, ConfigDict, Field

_ID_PATTERN: str = r"^[a-z][a-z0-9-]*$"
_ID_MAX_LENGTH: int = 128
_PARAM_KEY_PATTERN: str = r"^[a-z][a-z0-9_-]*$"

ID = Annotated[
    str,
    Field(
        pattern=_ID_PATTERN,
        max_length=_ID_MAX_LENGTH,
        description=(
            "Unique identifier string. Must start with a lowercase letter, "
            "followed by lowercase letters, digits, or hyphens. "
        ),
    ),
]

ParamKey = Annotated[
    str,
    Field(
        pattern=_PARAM_KEY_PATTERN,
        max_length=_ID_MAX_LENGTH,
        description=("Parameter key: like ID but also allows underscores."),
    ),
]

Description = Annotated[
    str | None,
    Field(
        default=None,
        description="Optional human-readable description string.",
    ),
]


def _keyed_map_schema(schema: dict[str, Any], pattern: str) -> None:
    """Restrict allowed keys of an object schema via ``propertyNames``.

    Pydantic emits ``patternProperties`` for constrained dict keys, but that does not
    restrict which keys are *allowed* in JSON Schema — only ``propertyNames`` does.
    """
    variants = schema.get("anyOf", [schema])
    for variant in variants:
        if variant.get("type") == "object":
            variant.pop("patternProperties", None)
            variant["propertyNames"] = {"pattern": pattern, "maxLength": _ID_MAX_LENGTH}
            break


def identifier_keyed_map_schema(schema: dict[str, Any]) -> None:
    """Restrict map keys to the ``ID`` pattern."""
    _keyed_map_schema(schema, _ID_PATTERN)


def param_keyed_map_schema(schema: dict[str, Any]) -> None:
    """Restrict map keys to the ``ParamKey`` pattern (allows underscores)."""
    _keyed_map_schema(schema, _PARAM_KEY_PATTERN)


SchemaVersion = Annotated[
    str,
    Field(
        pattern=r"^1(\.\d+(\.\d+)?)?$",
        description="Schema version.",
        examples=["1.0.0", "1.0", "1"],
        default="1.0.0",
    ),
]


class StrictModel(BaseModel):
    """Rejects unknown keys, strips whitespace, validates defaults."""

    model_config = ConfigDict(
        extra="forbid",
        str_strip_whitespace=True,
        validate_default=True,
        use_enum_values=True,
    )
