# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Template argument models for datax-rt component descriptors."""

from __future__ import annotations

__all__ = ["TemplateArgumentModel", "TemplateArgumentName", "TemplateModel"]

from typing import Annotated, Any, Self

from pydantic import Field, field_validator, model_validator

from datax_rt.core import DType
from datax_rt.schemas.base import ID, StrictModel

_TEMPLATE_ARGUMENT_PATTERN = r"^[A-Z][A-Za-z0-9_]*$"

TemplateArgumentName = Annotated[str, Field(pattern=_TEMPLATE_ARGUMENT_PATTERN)]
TemplateArgumentModel = TemplateArgumentName

_AliasBinding = dict[TemplateArgumentName, DType]
_AliasMap = Annotated[dict[ID, _AliasBinding], Field(min_length=1)]


class TemplateModel(StrictModel):
    """Template argument declarations for a generic node component."""

    arguments: list[TemplateArgumentName] = Field(min_length=1)
    aliases: _AliasMap | None = None

    @field_validator("arguments")
    @classmethod
    def _check_unique_arguments(cls, v: list[str]) -> list[str]:
        seen: set[str] = set()
        duplicates: list[str] = []
        for name in v:
            if name in seen and name not in duplicates:
                duplicates.append(name)
            seen.add(name)
        if duplicates:
            raise ValueError(f"template.arguments contains duplicates: {sorted(duplicates)}")
        return v

    @field_validator("aliases", mode="before")
    @classmethod
    def _coerce_alias_dtypes(cls, v: Any) -> Any:  # noqa: ANN401
        if not isinstance(v, dict):
            return v
        result: dict[str, dict[str, DType]] = {}
        for alias_id, binding in v.items():
            if not isinstance(binding, dict):
                return v
            coerced: dict[str, DType] = {}
            for arg, raw_val in binding.items():
                try:
                    coerced[arg] = DType(str(raw_val))
                except ValueError:
                    raise ValueError(f"alias '{alias_id}': '{raw_val}' is not a valid DType")
            result[alias_id] = coerced
        return result

    @model_validator(mode="after")
    def _check_aliases(self) -> Self:
        if self.aliases is None:
            return self

        arg_keys = set(self.arguments)
        for alias_id, binding in self.aliases.items():
            missing = arg_keys - set(binding.keys())
            if missing:
                raise ValueError(
                    f"alias '{alias_id}': missing bindings for arguments {sorted(missing)}"
                )
            for arg_name in binding:
                if arg_name not in arg_keys:
                    raise ValueError(
                        f"alias '{alias_id}': argument '{arg_name}' is not declared "
                        f"in template.arguments"
                    )
        return self
