# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""SoC link profile schema and catalog."""

from __future__ import annotations

__all__ = [
    "LinkProfile",
    "PortSlotProfile",
    "SocCatalog",
    "SocModel",
    "SubsystemProfile",
]

from pathlib import Path
from typing import Any

from pydantic import ConfigDict, Field

from datax_rt.schemas.base import StrictModel
from datax_rt.yaml import load_yaml


class PortSlotProfile(StrictModel):
    """Per-slot port configuration in a SoC link profile."""

    transport: str | None = None
    port: str | None = None  # pin a specific port descriptor id
    settings: dict[str, Any] = Field(default_factory=dict)


class LinkProfile(StrictModel):
    """A named link profile declared by a SoC subsystem."""

    id: str
    link: str  # link descriptor id
    settings: dict[str, Any] = Field(default_factory=dict)
    ports: dict[str, PortSlotProfile] = Field(default_factory=dict)


class SubsystemProfile(StrictModel):
    """Profile for one subsystem within a SoC."""

    model_config = ConfigDict(extra="ignore")

    links: list[LinkProfile] = Field(default_factory=list)


class SocModel(StrictModel):
    """Parsed soc.yaml for one SoC target."""

    model_config = ConfigDict(extra="ignore")

    subsystems: dict[str, SubsystemProfile] = Field(default_factory=dict)


class SocCatalog:
    """Holds parsed SocModel instances keyed by subsystem path."""

    def __init__(self) -> None:
        self._by_subsystem: dict[str, tuple[SocModel, SubsystemProfile]] = {}

    def load(self, soc_yaml: Path) -> None:
        """Parse a soc.yaml file and index its subsystems."""
        data = load_yaml(soc_yaml)
        model = SocModel.model_validate(data)
        for subsystem_id, profile in model.subsystems.items():
            self._by_subsystem[subsystem_id] = (model, profile)

    def profiles_for(self, subsystem: str) -> list[LinkProfile]:
        """Return the ordered link profiles for *subsystem*, or empty list."""
        entry = self._by_subsystem.get(subsystem)
        return entry[1].links if entry is not None else []
