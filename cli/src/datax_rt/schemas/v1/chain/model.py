# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""SignalChainModel — top-level signal chain model."""

from __future__ import annotations

from datax_rt.schemas.v1.chain.settings import ChainSettingsModel

__all__ = ["SignalChainModel"]

from typing import Self

from pydantic import Field, model_validator

from datax_rt.core import Platform
from datax_rt.schemas.base import ID, SchemaVersion, StrictModel

from .app_link import AppLinkModel
from .chain import ChainModel
from .targets import TargetModel


class SignalChainModel(StrictModel):
    """Root model for a signal chain descriptor file."""

    version: SchemaVersion
    name: str
    description: str | None = None
    platform: Platform
    settings: ChainSettingsModel | None = None
    targets: list[TargetModel] = Field(min_length=1)
    chains: list[ChainModel] = Field(min_length=1)
    links: list[AppLinkModel] = Field(default_factory=list)

    @model_validator(mode="after")
    def _check_exactly_one_parent(self) -> Self:
        parents = [t for t in self.targets if t.role == "parent"]
        if len(parents) != 1:
            raise ValueError(f"Exactly one target must have role 'parent', found {len(parents)}.")
        return self

    @model_validator(mode="after")
    def _check_target_ids_unique(self) -> Self:
        ids = [t.id for t in self.targets]
        if len(ids) != len(set(ids)):
            raise ValueError("Target ids must be unique.")
        return self

    @model_validator(mode="after")
    def _check_chain_ids_unique(self) -> Self:
        ids = [c.id for c in self.chains]
        if len(ids) != len(set(ids)):
            raise ValueError("Chain ids must be unique.")
        return self

    @model_validator(mode="after")
    def _check_target_refs_exist(self) -> Self:
        valid_ids = {t.id for t in self.targets}
        for chain in self.chains:
            if chain.target is not None and chain.target not in valid_ids:
                raise ValueError(f"Chain '{chain.id}' references unknown target '{chain.target}'.")
            for node in chain.nodes:
                if node.target is not None and node.target not in valid_ids:
                    raise ValueError(
                        f"Node '{node.id}' in chain '{chain.id}' references unknown "
                        f"target '{node.target}'."
                    )
        return self
