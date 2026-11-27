# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Parameter validation for component descriptors."""

from __future__ import annotations

__all__ = ["ComponentRules"]

import re
from typing import TYPE_CHECKING, Annotated, Any

from pydantic import AfterValidator, BaseModel, ConfigDict, Field, create_model

from datax_rt.schemas.v1.component.parameters import (
    ArrayValidation,
    BoolArrayParamModel,
    BoolParamModel,
    DoubleArrayParamModel,
    DoubleParamModel,
    FloatArrayParamModel,
    FloatParamModel,
    IntArrayParamModel,
    IntParamModel,
    NumericValidation,
    StringArrayParamModel,
    StringParamModel,
    StringValidation,
    UintArrayParamModel,
    UintParamModel,
)

if TYPE_CHECKING:
    from datax_rt.schemas.v1.component.model import ComponentModel
    from datax_rt.schemas.v1.component.parameters import ParameterDefinition


class ComponentRules:
    """Validates concrete parameter dicts against a component's declared constraints.

    Usage::

        rules = ComponentRules(registry["my-filter"])
        validated_params = rules.validate({"cutoff-freq": 1000.0})
    """

    def __init__(self, model: ComponentModel) -> None:
        self._validator = component_validator(model)

    def validate(self, params: dict[str, Any]) -> dict[str, Any]:
        """Validate and coerce *params* against the component's declared constraints.

        Returns the validated parameter dict.

        Raises:
            pydantic.ValidationError: If *params* fails constraint validation.
        """
        validated = self._validator.model_validate(params, by_alias=True)
        return validated.model_dump(by_alias=True)


# ---------------------------------------------------------------------------
# Constraint helpers
# ---------------------------------------------------------------------------


def _check_ne(v: Any, ne_val: Any) -> Any:  # noqa: ANN401
    if v == ne_val:
        raise ValueError(f"value must not equal {ne_val!r}")
    return v


def _check_one_of(v: Any, allowed: list[Any]) -> Any:  # noqa: ANN401
    if v not in allowed:
        raise ValueError(f"value must be one of {allowed!r}, got {v!r}")
    return v


def _check_unique(v: list[Any]) -> list[Any]:
    seen: set[Any] = set()
    for item in v:
        key = item if not isinstance(item, list) else tuple(item)
        if key in seen:
            raise ValueError(f"array elements must be unique, duplicate: {item!r}")
        seen.add(key)
    return v


def _check_element_bounds(v: list[Any], lo: Any, hi: Any) -> list[Any]:  # noqa: ANN401
    for item in v:
        if item < lo or item > hi:
            raise ValueError(f"element {item!r} out of bounds [{lo!r}, {hi!r}]")
    return v


def _check_element_one_of(v: list[Any], allowed: list[Any]) -> list[Any]:
    for item in v:
        if item not in allowed:
            raise ValueError(f"element {item!r} must be one of {allowed!r}")
    return v


def _check_subset_of(v: list[Any], superset: list[Any]) -> list[Any]:
    for item in v:
        if item not in superset:
            raise ValueError(f"element {item!r} is not in the allowed set {superset!r}")
    return v


# ---------------------------------------------------------------------------
# Field builders for each param kind
# ---------------------------------------------------------------------------


def _numeric_field(  # noqa: C901
    param: FloatParamModel | DoubleParamModel | IntParamModel | UintParamModel,
    py_type: type,
) -> tuple[Any, Any]:
    v = param.validation
    field_kwargs: dict[str, Any] = {}
    after_validators: list[Any] = []

    if v is not None:
        if v.bounds is not None:
            field_kwargs["ge"] = v.bounds[0]
            field_kwargs["le"] = v.bounds[1]
        if v.gt_eq is not None:
            field_kwargs["ge"] = v.gt_eq
        if v.lt_eq is not None:
            field_kwargs["le"] = v.lt_eq
        if v.gt is not None:
            field_kwargs["gt"] = v.gt
        if v.lt is not None:
            field_kwargs["lt"] = v.lt
        if v.multiple_of is not None:
            field_kwargs["multiple_of"] = v.multiple_of
        if v.ne is not None:
            _ne = v.ne
            after_validators.append(AfterValidator(lambda val, _ne=_ne: _check_ne(val, _ne)))
        if v.one_of is not None:
            _oo = v.one_of
            after_validators.append(AfterValidator(lambda val, _oo=_oo: _check_one_of(val, _oo)))
            field_kwargs["json_schema_extra"] = {"enum": list(v.one_of)}

    if param.enum is not None:
        _enum = param.enum
        after_validators.append(AfterValidator(lambda val, _oo=_enum: _check_one_of(val, _oo)))
        field_kwargs["json_schema_extra"] = {"enum": list(param.enum)}

    annotated_type: Any = py_type
    for av in after_validators:
        annotated_type = Annotated[annotated_type, av]

    default = param.default if not param.required else ...
    field_info = Field(
        default=default, alias=param.id, description=param.description, **field_kwargs
    )
    return annotated_type, field_info


def _string_field(param: StringParamModel) -> tuple[Any, Any]:
    v: StringValidation | None = param.validation
    field_kwargs: dict[str, Any] = {}
    after_validators: list[Any] = []

    if v is not None:
        if v.not_empty:
            field_kwargs["min_length"] = 1
        if v.regex is not None:
            field_kwargs["pattern"] = v.regex
        if v.min_length is not None:
            field_kwargs["min_length"] = v.min_length
        if v.max_length is not None:
            field_kwargs["max_length"] = v.max_length
        if v.ne is not None:
            _ne = v.ne
            after_validators.append(AfterValidator(lambda val, _ne=_ne: _check_ne(val, _ne)))
        if v.one_of is not None:
            _oo = v.one_of
            after_validators.append(AfterValidator(lambda val, _oo=_oo: _check_one_of(val, _oo)))
            field_kwargs["json_schema_extra"] = {"enum": list(v.one_of)}

    if param.enum is not None:
        _enum = param.enum
        after_validators.append(AfterValidator(lambda val, _oo=_enum: _check_one_of(val, _oo)))
        field_kwargs["json_schema_extra"] = {"enum": list(param.enum)}

    annotated_type: Any = str
    for av in after_validators:
        annotated_type = Annotated[annotated_type, av]

    default = param.default if not param.required else ...
    field_info = Field(
        default=default, alias=param.id, description=param.description, **field_kwargs
    )
    return annotated_type, field_info


def _bool_field(param: BoolParamModel) -> tuple[Any, Any]:
    default = param.default if not param.required else ...
    return bool, Field(default=default, alias=param.id, description=param.description)


def _array_field(  # noqa: C901
    param: FloatArrayParamModel
    | DoubleArrayParamModel
    | IntArrayParamModel
    | UintArrayParamModel
    | BoolArrayParamModel
    | StringArrayParamModel,
    elem_type: type,
) -> tuple[Any, Any]:
    v = param.validation
    field_kwargs: dict[str, Any] = {}
    after_validators: list[Any] = []

    if v is not None:
        if v.not_empty:
            field_kwargs["min_length"] = 1
        if v.fixed_size is not None:
            field_kwargs["min_length"] = v.fixed_size
            field_kwargs["max_length"] = v.fixed_size
        if v.size_gt is not None:
            field_kwargs["min_length"] = v.size_gt + 1
        if v.size_lt is not None:
            field_kwargs["max_length"] = v.size_lt - 1
        if v.unique:
            after_validators.append(AfterValidator(_check_unique))
        if v.element_bounds is not None:
            _lo, _hi = v.element_bounds
            after_validators.append(
                AfterValidator(lambda val, _lo=_lo, _hi=_hi: _check_element_bounds(val, _lo, _hi))
            )
        if v.element_one_of is not None:
            _eo = v.element_one_of
            after_validators.append(
                AfterValidator(lambda val, _eo=_eo: _check_element_one_of(val, _eo))
            )
        if v.subset_of is not None:
            _so = v.subset_of
            after_validators.append(AfterValidator(lambda val, _so=_so: _check_subset_of(val, _so)))

    annotated_type: Any = list[elem_type]  # type: ignore[valid-type]
    for av in after_validators:
        annotated_type = Annotated[annotated_type, av]

    default = param.default if not param.required else ...
    field_info = Field(
        default=default, alias=param.id, description=param.description, **field_kwargs
    )
    return annotated_type, field_info


# ---------------------------------------------------------------------------
# Dispatcher
# ---------------------------------------------------------------------------


def _param_to_field(param: ParameterDefinition) -> tuple[Any, Any]:  # noqa: PLR0911
    if isinstance(param, (FloatParamModel, DoubleParamModel)):
        return _numeric_field(param, float)
    if isinstance(param, (IntParamModel, UintParamModel)):
        return _numeric_field(param, int)
    if isinstance(param, BoolParamModel):
        return _bool_field(param)
    if isinstance(param, StringParamModel):
        return _string_field(param)
    if isinstance(param, (FloatArrayParamModel, DoubleArrayParamModel)):
        return _array_field(param, float)
    if isinstance(
        param,
        (IntArrayParamModel, UintArrayParamModel),
    ):
        return _array_field(param, int)
    if isinstance(param, BoolArrayParamModel):
        return _array_field(param, bool)
    if isinstance(param, StringArrayParamModel):
        return _array_field(param, str)
    raise TypeError(f"Unsupported parameter type: {type(param)}")  # pragma: no cover


# ---------------------------------------------------------------------------
# Private builder
# ---------------------------------------------------------------------------


def component_validator(descriptor: ComponentModel) -> type[BaseModel]:
    """Build a dynamic Pydantic validator model from a ComponentModel descriptor."""
    definitions = (
        descriptor.parameters.definitions if descriptor.parameters is not None else None
    ) or []

    field_definitions: dict[str, tuple[Any, Any]] = {}
    for param in definitions:
        snake_name = re.sub(r"-", "_", param.id)
        annotated_type, field_info = _param_to_field(param)
        field_definitions[snake_name] = (annotated_type, field_info)

    return create_model(  # type: ignore[call-overload]
        f"{descriptor.id}_params",
        __config__=ConfigDict(
            extra="forbid",
            populate_by_name=True,
        ),
        **field_definitions,  # pyright: ignore[reportArgumentType]
    )
