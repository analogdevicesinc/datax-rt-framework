# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Target models for signal chain YAML descriptors."""

from __future__ import annotations

__all__ = ["TargetModel"]

from typing import Any

from pydantic import Field, field_validator

from datax_rt.core.enums import Platform, TargetRole
from datax_rt.schemas.base import ID, StrictModel

from .iio import IioModel


def _iio_field_schema_extra(schema: dict[str, Any]) -> None:
    """Replace the JSON schema for iio with a simple boolean | null."""
    schema.pop("anyOf", None)
    schema.pop("$ref", None)
    schema["anyOf"] = [{"type": "boolean"}, {"type": "null"}]


class TargetModel(StrictModel):
    """An execution target (hardware cluster) participating in a signal chain."""

    id: ID = Field(description="Cluster identifier referenced by chains and nodes.")
    role: TargetRole
    target: str = Field(description="Target hardware identifier string.")
    platform: Platform | None = (
        None  # none -> inherit from chain; if provided, override chain platform value
    )
    iio: IioModel | None = Field(
        default=None,
        description="Enable IIO tap for this target. Set to true to enable with defaults.",
        json_schema_extra=_iio_field_schema_extra,
    )

    @field_validator("iio", mode="before")
    @classmethod
    def _normalize_iio(cls, v: Any) -> Any:  # noqa: ANN401
        if v is True:
            return {}
        if v is False:
            return None
        return v
