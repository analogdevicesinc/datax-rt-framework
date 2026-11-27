# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""IIO configuration model for signal chain descriptors."""

from __future__ import annotations

__all__ = ["IioModel"]

from typing import Any

from pydantic import Field

from datax_rt.schemas.base import ID, StrictModel


class IioModel(StrictModel):
    """Resolved IIO tap configuration for a chain.

    Users write ``iio: true``; the resolve_iio_config pass populates the
    remaining fields from the component registry.
    """

    sink_class_name: str | None = Field(
        default=None,
        description="C++ class name of the IIO sink node (resolved by pass).",
    )
    sink_header: str | None = Field(
        default=None,
        description="C++ header for the IIO sink node (resolved by pass).",
    )
    sink_cmake_module: str | None = Field(
        default=None,
        description="CMake target for the IIO sink library (resolved by pass).",
    )
    parameters: dict[ID, Any] | None = Field(
        default=None,
        description="Parameters passed to the IIO sink node at instantiation.",
    )
