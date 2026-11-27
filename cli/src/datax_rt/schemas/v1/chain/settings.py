# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Chain settings schema model."""

from __future__ import annotations

__all__ = ["ChainSettingsModel"]

from typing import Any

from pydantic import ConfigDict, Field, field_validator

from datax_rt.core.enums import LogLevel
from datax_rt.schemas.base import StrictModel


def _exclude_null_from_schema(schema: dict[str, Any]) -> None:
    """Remove null entries from anyOf in a JSON schema field."""
    if "anyOf" in schema:
        schema["anyOf"] = [s for s in schema["anyOf"] if s.get("type") != "null"]
        if len(schema["anyOf"]) == 1:
            single = schema["anyOf"].pop()
            del schema["anyOf"]
            schema.update(single)


class ChainSettingsModel(StrictModel):
    """Application-level settings embedded in a signal chain YAML."""

    model_config = ConfigDict(**StrictModel.model_config, populate_by_name=True)

    log_level: LogLevel | None = Field(
        default=LogLevel.INF,
        alias="log-level",
        validate_default=False,
        json_schema_extra=_exclude_null_from_schema,
    )

    @field_validator("log_level", mode="before")
    @classmethod
    def _coerce_log_level(cls, v: Any) -> Any:  # noqa: ANN401
        if v is None:
            raise ValueError("null is not allowed for log-level")
        if isinstance(v, str):
            try:
                return LogLevel[v]
            except KeyError:
                raise ValueError(
                    f"Invalid log level name: {v!r}; expected one of {[e.name for e in LogLevel]}"
                )
        return v
