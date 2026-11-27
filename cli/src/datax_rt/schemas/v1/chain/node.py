# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Node models for signal chain YAML descriptors."""

from __future__ import annotations

__all__ = ["NodeModel"]

from typing import Any

from pydantic import Field

from datax_rt.schemas.base import ID, ParamKey, StrictModel, param_keyed_map_schema


class NodeModel(StrictModel):
    """A single component instance within a signal processing chain.

    Signal flow is determined by position in the parent chain's ``nodes`` list —
    sources first, sinks last. There is no explicit connections block.
    """

    id: ID = Field(description="Unique node identifier within the chain.")
    target: ID | None = Field(
        default=None,
        description="Per-node target override; takes precedence over the chain-level target.",
    )
    parameters: dict[ParamKey, Any] | None = Field(
        default=None,
        description="Parameter key-value pairs passed to the component at instantiation.",
        json_schema_extra=param_keyed_map_schema,
    )
