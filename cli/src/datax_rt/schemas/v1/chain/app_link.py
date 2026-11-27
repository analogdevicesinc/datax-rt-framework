# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Application link override model."""

from __future__ import annotations

__all__ = ["AppLinkModel", "EndpointOverride"]

from typing import Any

from pydantic import Field, model_validator

from datax_rt.schemas.base import StrictModel


class EndpointOverride(StrictModel):
    """Per-endpoint overrides within an app link entry."""

    use: str | None = None
    settings: dict[str, Any] = Field(default_factory=dict)
    ports: dict[str, dict[str, Any]] = Field(default_factory=dict)  # slot -> port setting overrides


class AppLinkModel(StrictModel):
    """An explicit link entry in the app YAML links: block."""

    between: tuple[str, str]
    use: str | None = None
    settings: dict[str, Any] = Field(default_factory=dict)
    endpoints: dict[str, EndpointOverride] = Field(default_factory=dict)

    @model_validator(mode="after")
    def _check_endpoint_ids_in_between(self) -> AppLinkModel:
        for ep_id in self.endpoints:
            if ep_id not in self.between:
                raise ValueError(
                    f"endpoints key '{ep_id}' is not one of the targets in 'between': "
                    f"{list(self.between)}"
                )
        return self
