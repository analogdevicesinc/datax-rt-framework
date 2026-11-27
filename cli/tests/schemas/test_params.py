# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Unit tests for v1 parameter type models — custom validators and domain logic."""

from __future__ import annotations

import pytest
from pydantic import TypeAdapter, ValidationError

from datax_rt.schemas.v1.component.parameters import (
    DoubleParamModel,
    FloatParamModel,
    IntParamModel,
    NumericArrayParamModel,
    NumericParamModel,
    ParameterDefinition,
    StringParamModel,
    UintParamModel,
)

_ta: TypeAdapter[ParameterDefinition] = TypeAdapter(ParameterDefinition)


class TestBoolRejection:
    """Tests the custom _reject_bool field_validator."""

    def test_int_rejects_bool_default(self) -> None:
        with pytest.raises(ValidationError, match="bool"):
            IntParamModel(id="p", type="int", default=True)

    def test_uint_rejects_bool_default(self) -> None:
        with pytest.raises(ValidationError, match="bool"):
            UintParamModel(id="p", type="uint", default=True)


class TestEnumField:
    """Tests the custom _check_enum model_validator."""

    def test_valid_string_enum(self) -> None:
        p = StringParamModel(id="p", type="string", enum=["a", "b", "c"], default="a")
        assert p.default == "a"

    def test_invalid_string_enum_default(self) -> None:
        with pytest.raises(ValidationError, match="must be one of"):
            StringParamModel(id="p", type="string", enum=["a", "b"], default="z")

    def test_valid_int_enum(self) -> None:
        p = UintParamModel(id="p", type="uint", enum=[0, 1, 2], default=1)
        assert p.default == 1

    def test_invalid_int_enum_default(self) -> None:
        with pytest.raises(ValidationError, match="must be one of"):
            IntParamModel(id="p", type="int", enum=[10, 20], default=99)

    def test_enum_without_default(self) -> None:
        p = StringParamModel(id="p", type="string", enum=["x", "y"])
        assert p.default is None


class TestValidationField:
    """Tests custom validation model parsing and cross-type constraints."""

    def test_bounds(self) -> None:
        p = DoubleParamModel(id="p", type="double", validation={"bounds": [0.0, 10.0]})
        assert p.validation is not None
        assert p.validation.bounds == (0.0, 10.0)

    def test_multiple_validators(self) -> None:
        p = DoubleParamModel(id="p", type="double", validation={"bounds": [0.0, 10.0], "ne": 0.0})
        assert p.validation is not None
        assert p.validation.bounds == (0.0, 10.0)
        assert p.validation.ne == 0.0

    def test_not_empty_flag(self) -> None:
        p = StringParamModel(id="p", type="string", validation={"not-empty": True})
        assert p.validation is not None
        assert p.validation.not_empty is True

    def test_unknown_validator_rejected(self) -> None:
        with pytest.raises(ValidationError):
            DoubleParamModel(id="p", type="double", validation={"invalid": 1.0})

    def test_string_validator_on_numeric_rejected(self) -> None:
        with pytest.raises(ValidationError):
            FloatParamModel(id="p", type="float", validation={"regex": "^a$"})

    def test_float_args_rejected_on_int_validator(self) -> None:
        with pytest.raises(ValidationError):
            IntParamModel(id="p", type="int", validation={"bounds": [0.5, 10.5]})

    def test_int_args_accepted_on_float_validator(self) -> None:
        p = FloatParamModel(id="p", type="float", validation={"bounds": [0, 10]})
        assert p.validation is not None
        assert p.validation.bounds == (0, 10)

    def test_bounds_requires_two_args(self) -> None:
        with pytest.raises(ValidationError):
            FloatParamModel(id="p", type="float", validation={"bounds": [1.0]})

    def test_not_empty_rejects_non_bool(self) -> None:
        with pytest.raises(ValidationError):
            StringParamModel(id="p", type="string", validation={"not-empty": 1})


class TestParameterRouter:
    """Tests discriminated union routing for the domain type system."""

    def test_routes_float(self) -> None:
        p = _ta.validate_python({"id": "p", "type": "float", "default": 1.0})
        assert isinstance(p, NumericParamModel)
        assert p.type == "float"

    def test_routes_int(self) -> None:
        p = _ta.validate_python({"id": "p", "type": "int", "default": 42})
        assert isinstance(p, NumericParamModel)
        assert p.type == "int"

    def test_routes_float_array(self) -> None:
        p = _ta.validate_python({"id": "p", "type": "float_array", "default": [1.0]})
        assert isinstance(p, NumericArrayParamModel)

    def test_unknown_type_rejected(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python({"id": "p", "type": "unknown"})

    def test_old_choice_type_rejected(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python({"id": "p", "type": "choice", "choices": ["a"]})

    def test_float_default_rejected_for_int_type(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python({"id": "p", "type": "int", "default": 1.5})
