# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Parameter include models for datax-rt component descriptors."""

from __future__ import annotations

__all__ = ["IncludeFormat", "IncludeList", "ParametersIncludeModel"]

from enum import StrEnum
from typing import Annotated, Any, Self

from pydantic import Field, model_validator

from datax_rt.schemas.base import StrictModel


class IncludeFormat(StrEnum):
    """Source format for a parameters_include block."""

    COMPONENT = "component"
    DTS_BINDING_ZEPHYR = "dts-binding-zephyr"


class ParametersIncludeModel(StrictModel):
    """Single parameter-include entry."""

    path: Annotated[
        str,
        Field(
            min_length=1,
            description=(
                "Relative path to the component descriptor file to include parameters from."
            ),
            examples=["../base/component.yaml", "../../shared/params.yaml"],
        ),
    ]
    format: IncludeFormat = Field(
        default=IncludeFormat.COMPONENT,
        description="Parsing format of the referenced descriptor. Defaults to 'component'.",
    )
    allow_list: list[str] | None = Field(
        default=None,
        description=(
            "Explicit list of parameter names to import. "
            "When set, only these parameters are included. Mutually exclusive with block_list."
        ),
        examples=[["gain", "offset"], ["sample_rate"]],
    )
    block_list: list[str] | None = Field(
        default=None,
        description=(
            "List of parameter names to exclude from the import. "
            "All other parameters are included. Mutually exclusive with allow_list."
        ),
        examples=[["internal_debug_flag"]],
    )

    @model_validator(mode="after")
    def _allow_block_exclusive(self) -> Self:
        if self.allow_list is not None and self.block_list is not None:
            raise ValueError("allow_list and block_list are mutually exclusive")
        return self


def _include_list_json_schema_extra(schema: dict[str, Any]) -> None:
    schema["defaultSnippets"] = [
        {
            "label": "Include parameters from component",
            "description": "Merge parameters from an external component descriptor",
            "body": [{"path": "${1:path/to/component.yaml}"}],
        },
        {
            "label": "Include parameters with allow list",
            "description": "Merge a subset of parameters from an external component descriptor",
            "body": [{"path": "${1:path/to/component.yaml}", "allow_list": ["${2:param_name}"]}],
        },
    ]


IncludeList = Annotated[
    list[ParametersIncludeModel] | None,
    Field(
        default=None,
        description=(
            "List of external component descriptors whose "
            "parameters are merged into this component. "
            "Mutually exclusive with 'template'."
        ),
        examples=[
            [{"path": "../base/component.yaml"}],
            [{"path": "../base/component.yaml", "allow_list": ["gain", "offset"]}],
        ],
        json_schema_extra=_include_list_json_schema_extra,
    ),
]
