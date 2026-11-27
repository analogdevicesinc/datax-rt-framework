# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Chain models for signal chain YAML descriptors."""

from __future__ import annotations

__all__ = ["ChainModel"]

from typing import Any

from pydantic import Field

from datax_rt.schemas.base import ID, StrictModel, identifier_keyed_map_schema

from .node import NodeModel


class ChainModel(StrictModel):
    """A single named signal processing chain with an ordered sequence of nodes.

    Signal flows from the first node (source) through processing nodes to the last
    node (sink) by position. There is no explicit connections block.
    """

    id: ID = Field(description="Unique chain identifier.")
    target: ID | None = Field(
        default=None,
        description=(
            "Default target for all nodes in this chain. Required if no per-node target is set."
        ),
    )
    parameters: dict[str, Any] | None = Field(
        default=None,
        description="Chain-level parameter defaults; node-level parameters take precedence.",
    )
    nodes: list[NodeModel] = Field(
        min_length=1,
        description=(
            "Ordered node list (min 1). Signal flows source → processor → sink by position."
        ),
    )
