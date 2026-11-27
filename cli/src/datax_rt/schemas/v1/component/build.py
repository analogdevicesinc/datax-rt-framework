# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Build configuration models for datax-rt component descriptors."""

from __future__ import annotations

__all__ = [
    "BuildModel",
    "ZephyrIntegrationModel",
]

from typing import Annotated

from pydantic import ConfigDict, Field

from datax_rt.schemas.base import StrictModel

_KconfigEntry = Annotated[str, Field(pattern=r"^CONFIG_[A-Z0-9_]+=.+$")]


class ZephyrIntegrationModel(StrictModel):
    """Zephyr-specific integration artifacts for codegen."""

    kconfig: list[_KconfigEntry] = Field(default_factory=list)
    conf: list[str] = Field(default_factory=list)
    overlay: list[str] = Field(default_factory=list)


class BuildModel(StrictModel):
    """Codegen integration metadata for a component."""

    model_config = ConfigDict(**StrictModel.model_config, populate_by_name=True)

    class_name: str | None = Field(default=None, alias="class-name")
    cmake_module: str | None = Field(
        default=None,
        alias="cmake-module",
        pattern=r"^([a-z][a-z0-9_]*::)?[A-Za-z0-9_-]+$",
        description="Module name, or '<namespace>::<name>' for a non-dxrt namespace.",
    )
    header: str | dict[str, str] | None = None
    factory: str = "create"
    needs_host_id: bool = Field(default=False, alias="needs-host-id")
    needs_iio_server: bool = Field(default=False, alias="needs-iio-server")
    zephyr: ZephyrIntegrationModel | None = None
