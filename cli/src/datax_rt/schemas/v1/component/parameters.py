# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Parameter type models for datax-rt component descriptors."""

from __future__ import annotations

__all__ = [
    "BoolArrayParamModel",
    "BoolParamModel",
    "DoubleArrayParamModel",
    "DoubleParamModel",
    "FloatArrayParamModel",
    "FloatParamModel",
    "IntArrayParamModel",
    "IntParamModel",
    "NumericArrayParamModel",
    "NumericParamModel",
    "ParameterDefinition",
    "ParameterGroupEntryModel",
    "ParametersModel",
    "StringArrayParamModel",
    "StringParamModel",
    "UintArrayParamModel",
    "UintParamModel",
]

from typing import Annotated, Any, Literal, Self

from pydantic import Field, field_validator, model_validator

from datax_rt.schemas.base import ID, StrictModel


def _validate_enum(model: Any) -> None:  # noqa: ANN401
    """Raise if *default* is set but not contained in *enum*."""
    if model.enum is not None and model.default is not None and model.default not in model.enum:
        raise ValueError(f"default '{model.default}' must be one of {model.enum}")


def _reject_non_bool(v: object) -> object:
    """Reject non-bool values for flag-style validator fields."""
    if v is not None and not isinstance(v, bool):
        raise ValueError("expected true or null")
    return v


# ---------------------------------------------------------------------------
# Validation models
# ---------------------------------------------------------------------------


class NumericValidation[T](StrictModel):
    """Validation rules for numeric scalar parameters."""

    bounds: tuple[T, T] | None = Field(
        default=None,
        examples=[[0.0, 100.0], [1, 10]],
        description="Lower and upper bounds `[min, max]` (inclusive).",
    )
    lt: T | None = Field(
        default=None,
        alias="lt",
        description="Value must be less than the specified value.",
        examples=[10.0],
    )
    gt: T | None = Field(
        default=None,
        alias="gt",
        description="Value must be greater than the specified value.",
        examples=[0.0],
    )
    lt_eq: T | None = Field(
        default=None,
        alias="lt-eq",
        description="Value must be less than or equal to the specified value.",
        examples=[10.0],
    )
    gt_eq: T | None = Field(
        default=None,
        alias="gt-eq",
        description="Value must be greater than or equal to the specified value.",
        examples=[0.0],
    )
    ne: T | None = Field(
        default=None,
        description="Value must not be equal to the specified value.",
        examples=[0.0],
    )
    multiple_of: T | None = Field(
        default=None,
        alias="multiple-of",
        description="Value must be a multiple of the specified value.",
        examples=[1.0],
    )
    one_of: list[T] | None = Field(
        default=None,
        alias="one-of",
        description="Value must be one of the specified values.",
        examples=[[0.0, 1.0, 10.0]],
    )


class StringValidation(StrictModel):
    """Validation rules for string scalar parameters."""

    not_empty: Literal[True] | None = Field(
        default=None, alias="not-empty", description="Value must not be an empty string."
    )
    ne: str | None = Field(
        default=None, description="Value must not be equal to the specified value.", examples=[""]
    )
    regex: str | None = Field(
        default=None,
        description="Value must match the specified regular expression.",
        examples=["^.*$"],
    )
    min_length: int | None = Field(
        default=None, alias="min-length", description="Minimum length of the string.", examples=[1]
    )
    max_length: int | None = Field(
        default=None,
        alias="max-length",
        description="Maximum length of the string.",
        examples=[255],
    )
    one_of: list[str] | None = Field(
        default=None,
        alias="one-of",
        description="Value must be one of the specified values.",
    )

    @field_validator("not_empty", mode="before")
    @classmethod
    def _check_not_empty(cls, v: object) -> object:
        return _reject_non_bool(v)


class ArrayValidation[T](StrictModel):
    """Validation rules for array parameters."""

    not_empty: Literal[True] | None = Field(
        default=None, alias="not-empty", description="Array must not be empty."
    )
    unique: Literal[True] | None = Field(
        default=None, alias="unique", description="Array elements must be unique."
    )
    fixed_size: int | None = Field(default=None, alias="fixed-size")
    size_gt: int | None = Field(default=None, alias="size-gt")
    size_lt: int | None = Field(default=None, alias="size-lt")
    element_bounds: tuple[T, T] | None = Field(default=None, alias="element-bounds")
    element_one_of: list[T] | None = Field(default=None, alias="element-one-of")
    subset_of: list[T] | None = Field(default=None, alias="subset-of")

    @field_validator("not_empty", "unique", mode="before")
    @classmethod
    def _check_flags(cls, v: object) -> object:
        return _reject_non_bool(v)


# ---------------------------------------------------------------------------
# Generic base models
# ---------------------------------------------------------------------------


class ParamBase(StrictModel):
    """Shared fields for all parameter types."""

    id: ID
    description: str | None = None
    required: bool = False
    read_only: bool = False


class ScalarParamBase[T](ParamBase):
    """Base for scalar parameter types."""

    default: T | None = None


class ArrayParamBase[T](ParamBase):
    """Base for array parameter types."""

    default: list[T] | None = None


class FormatModel(StrictModel):
    format: Literal["hex"] | None = None


# ---------------------------------------------------------------------------
# Numeric scalar parameters
# ---------------------------------------------------------------------------


class NumericParamModel[T](ScalarParamBase[T]):
    """Base for numeric scalar parameters.

    Provides *enum*, *validation*, bool rejection, and enum consistency
    checks.  Concrete models below narrow the ``type`` literal.
    """

    enum: list[T] | None = None
    validation: NumericValidation[T] | None = None

    @field_validator("default", mode="before")
    @classmethod
    def _reject_bool(cls, v: object) -> object:
        if isinstance(v, bool):
            raise ValueError("default must be a number, not bool")  # noqa: TRY004
        return v

    @model_validator(mode="after")
    def _check_enum(self) -> Self:
        _validate_enum(self)
        return self


class FloatParamModel(NumericParamModel[float]):
    """Float scalar parameter (C++ type: float)."""

    type: Literal["float"]


class DoubleParamModel(NumericParamModel[float]):
    """Double scalar parameter (C++ type: double)."""

    type: Literal["double"]


class IntParamModel(NumericParamModel[int], FormatModel):
    """Signed 32-bit integer parameter (C++ type: int32_t)."""

    type: Literal["int"]


class UintParamModel(NumericParamModel[int], FormatModel):
    """Unsigned 32-bit integer parameter (C++ type: uint32_t)."""

    type: Literal["uint"]


class BoolParamModel(ScalarParamBase[bool]):
    """Boolean parameter (C++ type: bool)."""

    type: Literal["bool"]


class StringParamModel(ScalarParamBase[str]):
    """String parameter (C++ type: std::string)."""

    type: Literal["string"]
    enum: list[str] | None = None
    validation: StringValidation | None = None

    @model_validator(mode="after")
    def _check_enum(self) -> Self:
        _validate_enum(self)
        return self


# ---------------------------------------------------------------------------
# Numeric array parameters
# ---------------------------------------------------------------------------


class NumericArrayParamModel[T](ArrayParamBase[T]):
    """Base for numeric array parameters.

    Concrete models below narrow the ``type`` literal.
    """

    validation: ArrayValidation[T] | None = None


class FloatArrayParamModel(NumericArrayParamModel[float]):
    """Float array parameter (C++ type: std::vector<float>)."""

    type: Literal["float_array"]


class DoubleArrayParamModel(NumericArrayParamModel[float]):
    """Double array parameter (C++ type: std::vector<double>)."""

    type: Literal["double_array"]


class IntArrayParamModel(NumericArrayParamModel[int]):
    """Int array parameter (C++ type: std::vector<int32_t>)."""

    type: Literal["int_array"]


class UintArrayParamModel(NumericArrayParamModel[int]):
    """Uint array parameter (C++ type: std::vector<uint32_t>)."""

    type: Literal["uint_array"]


# ---------------------------------------------------------------------------
# Non-numeric array parameters
# ---------------------------------------------------------------------------


class BoolArrayParamModel(ArrayParamBase[bool]):
    """Boolean array parameter (C++ type: std::vector<bool>)."""

    type: Literal["bool_array"]
    validation: ArrayValidation[bool] | None = None


class StringArrayParamModel(ArrayParamBase[str]):
    """String array parameter (C++ type: std::vector<std::string>)."""

    type: Literal["string_array"]
    validation: ArrayValidation[str] | None = None


# ---------------------------------------------------------------------------
# Discriminated union
# ---------------------------------------------------------------------------


ParameterDefinition = Annotated[
    FloatParamModel
    | DoubleParamModel
    | IntParamModel
    | UintParamModel
    | BoolParamModel
    | StringParamModel
    | FloatArrayParamModel
    | DoubleArrayParamModel
    | IntArrayParamModel
    | UintArrayParamModel
    | BoolArrayParamModel
    | StringArrayParamModel,
    Field(discriminator="type"),
]


# ---------------------------------------------------------------------------
# Groups
# ---------------------------------------------------------------------------


class ParameterGroupEntryModel(StrictModel):
    """A named parameter group: description + parameter names."""

    id: ID
    description: str | None = None
    params: list[str] = Field(min_length=1, examples=[["param-id-1", "param-id-2"]])


class ParametersModel(StrictModel):
    """Parameters block: definitions, groups, and mutual exclusion."""

    definitions: list[ParameterDefinition] | None = None
    groups: list[ParameterGroupEntryModel] | None = None
    mutual_exclusion: list[list[ID]] | None = Field(
        default=None, alias="mutual-exclusion", examples=[[["group-id-1", "group-id-2"]]]
    )
