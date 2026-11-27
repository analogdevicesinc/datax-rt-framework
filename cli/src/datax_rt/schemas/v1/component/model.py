# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Top level component descriptor model."""

from __future__ import annotations

__all__ = [
    "ComponentModel",
    "DtsBindingInfo",
    "LinkSpec",
    "PeripheralCondition",
    "PortSpec",
]

from pathlib import Path
from typing import Any, Literal, Self

from pydantic import Field, ValidationInfo, model_validator

from datax_rt.codegen.filters import pascal_case
from datax_rt.core import ComponentRole, ComponentType
from datax_rt.core.enums import Platform
from datax_rt.schemas.base import ID, Description, SchemaVersion, StrictModel

from .build import BuildModel
from .dataflow import DataflowModel
from .include import IncludeList
from .parameters import ParametersModel
from .template import TemplateModel


class DtsBindingInfo(StrictModel):
    """Metadata from a dts-binding-zephyr include: compatible string and source path."""

    compatible: str
    source_path: str


class PeripheralCondition(StrictModel):
    """A conditional peripheral enable: if all 'when' params match, enable the peripheral."""

    when: dict[str, Any] = Field(default_factory=dict)
    enable: str


class PortSpec(StrictModel):
    """Type-specific block for port descriptors (type: port)."""

    transports: list[str]
    platforms: list[Platform]


class LinkSpec(StrictModel):
    """Type-specific block for link descriptors (type: link)."""

    reach: Literal["on-chip", "off-chip"]
    platforms: list[Platform] | None = None
    ports: list[str] = Field(default_factory=list)


class ComponentModel(StrictModel):
    """Model for a component descriptor file."""

    version: SchemaVersion
    id: ID
    type: ComponentType = ComponentType.NODE
    description: Description = None
    template: TemplateModel | None = None

    include: IncludeList = None
    parameters: ParametersModel | None = None
    dts_bindings: list[DtsBindingInfo] = Field(default_factory=list)
    requires_peripherals: list[PeripheralCondition] = Field(
        default_factory=list, alias="requires-peripherals"
    )

    dataflow: DataflowModel | None = None
    build: BuildModel = Field(default_factory=BuildModel)

    port: PortSpec | None = None
    link: LinkSpec | None = None

    @model_validator(mode="after")
    def _check_type_specific_blocks(self) -> Self:
        if self.type == ComponentType.PORT:
            if self.port is None:
                raise ValueError("port: block is required when type: port")
            if self.dataflow is not None or self.template is not None:
                raise ValueError("dataflow and template are only allowed on type: node")
        elif self.type == ComponentType.LINK:
            if self.link is None:
                raise ValueError("link: block is required when type: link")
            if self.dataflow is not None or self.template is not None:
                raise ValueError("dataflow and template are only allowed on type: node")
        else:
            if self.port is not None:
                raise ValueError("port: block is only allowed when type: port")
            if self.link is not None:
                raise ValueError("link: block is only allowed when type: link")
        return self

    @property
    def role(self) -> ComponentRole:
        """Topological role inferred from the dataflow block."""
        if self.dataflow is None:
            return ComponentRole.ANY
        inp = self.dataflow.input
        out = self.dataflow.output
        if (inp is None or not inp) and out is not None:
            return ComponentRole.SOURCE
        if inp and out is None:
            return ComponentRole.SINK
        if inp and out is not None:
            return ComponentRole.PROCESS
        return ComponentRole.ANY

    @model_validator(mode="after")
    def _default_build_fields(self, info: ValidationInfo) -> Self:
        if self.type != ComponentType.NODE:
            return self

        build_updates: dict[str, str] = {}

        if self.build.class_name is None:
            build_updates["class_name"] = f"{pascal_case(self.id)}{pascal_case(str(self.type))}"

        if self.build.cmake_module is None:
            build_updates["cmake_module"] = self.id.replace("-", "_")

        if self.build.header is None:
            source_path = info.context.get("source_path") if info.context else None
            if source_path is not None:
                resolved_source = Path(source_path)
                build_updates["header"] = f"{resolved_source.stem}.hpp"

        if not build_updates:
            return self

        build = self.build.model_copy(update=build_updates)
        return self.model_copy(update={"build": build})

    @model_validator(mode="after")
    def _check_template_and_include_exclusive(self) -> Self:
        if self.template is not None and self.include is not None:
            msg = (
                "A descriptor MUST NOT declare both 'template' and 'include'. "
                "These blocks are mutually exclusive."
            )
            raise ValueError(msg)
        return self

    @model_validator(mode="after")
    def _check_mutual_exclusion_requires_groups(self) -> Self:
        if not self.parameters:
            return self
        if self.parameters.mutual_exclusion and not self.parameters.groups:
            raise ValueError("mutual_exclusion requires groups to be defined")
        return self

    @model_validator(mode="after")
    def _check_mutual_exclusion_non_empty(self) -> Self:
        if not self.parameters:
            return self
        if self.parameters.mutual_exclusion is not None and not self.parameters.mutual_exclusion:
            raise ValueError("mutual_exclusion must not be an empty list")
        return self

    @model_validator(mode="after")
    def _check_parameter_group_membership_uniqueness(self) -> Self:
        if not self.parameters or not self.parameters.groups:
            return self
        seen: dict[str, str] = {}
        for entry in self.parameters.groups:
            for param_name in entry.params:
                if param_name in seen:
                    raise ValueError(
                        f"Parameter '{param_name}' appears in both group '{seen[param_name]}' "
                        f"and group '{entry.id}' — a parameter must belong to at most one group"
                    )
                seen[param_name] = entry.id
        return self

    @model_validator(mode="after")
    def _check_mutual_exclusion_cross_entry_uniqueness(self) -> Self:
        if not self.parameters or not self.parameters.mutual_exclusion:
            return self
        seen: dict[str, int] = {}
        for idx, exclusion_entry in enumerate(self.parameters.mutual_exclusion):
            for group_name in exclusion_entry:
                if group_name in seen:
                    raise ValueError(
                        f"Group '{group_name}' appears in both mutual_exclusion entry "
                        f"{seen[group_name]} and entry {idx} — a group may appear in at most "
                        "one entry"
                    )
                seen[group_name] = idx
        return self

    @model_validator(mode="after")
    def _check_mutual_exclusion_name_references(self) -> Self:
        if self.include is not None:
            return self
        if (
            not self.parameters
            or not self.parameters.mutual_exclusion
            or not self.parameters.groups
        ):
            return self
        group_names = {entry.id for entry in self.parameters.groups}
        for exclusion_entry in self.parameters.mutual_exclusion:
            for gn in exclusion_entry:
                if gn not in group_names:
                    raise ValueError(f"mutual_exclusion references unknown group '{gn}'")
        return self
