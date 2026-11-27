# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ParameterSpecModel — custom validators, YAML fixtures, and edge cases."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import TypeAdapter, ValidationError

from datax_rt.schemas.v1.component.parameters import (
    NumericParamModel,
    ParameterDefinition,
    StringParamModel,
)
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "parameters"
_ta: TypeAdapter[list[ParameterDefinition]] = TypeAdapter(list[ParameterDefinition])


def _load(name: str) -> dict[str, ParameterDefinition]:
    params = _ta.validate_python(load_yaml(_FIXTURES / name))
    return {p.id: p for p in params}


class TestFixtures:
    def test_scalars_fixture(self) -> None:
        params = _load("scalars.yaml")
        assert set(params) == {
            "p-float",
            "p-double",
            "p-int",
            "p-uint",
            "p-bool",
            "p-string",
        }
        assert isinstance(params["p-float"], NumericParamModel)
        assert params["p-float"].default == 1.0
        assert params["p-bool"].default is True

    def test_arrays_fixture(self) -> None:
        params = _load("arrays.yaml")
        assert "p-float-array" in params
        assert "p-bool-array" in params

    def test_with_required_fixture(self) -> None:
        params = _load("with_required.yaml")
        channel = params["channel"]
        assert channel.required is True

    def test_with_read_only_fixture(self) -> None:
        params = _load("with_read_only.yaml")
        p = next(iter(params.values()))
        assert p.read_only is True

    def test_with_enum_fixture(self) -> None:
        params = _load("with_enum.yaml")
        assert isinstance(params["mode"], StringParamModel)
        assert params["mode"].enum == ["low", "medium", "high"]
        assert params["mode"].default == "low"


class TestEnum:
    """Tests the custom _check_enum model_validator."""

    def test_enum_default_must_be_in_enum(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python([{"id": "p", "type": "float", "enum": [1.0, 2.0], "default": 3.0}])

    def test_enum_without_default_accepted(self) -> None:
        p = _ta.validate_python([{"id": "p", "type": "int", "enum": [1, 2, 3]}])
        assert isinstance(p[0], NumericParamModel)

    def test_string_enum(self) -> None:
        p = _ta.validate_python([{"id": "p", "type": "string", "enum": ["a", "b"], "default": "a"}])
        assert isinstance(p[0], StringParamModel)

    def test_bool_has_no_enum_field(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python([{"id": "p", "type": "bool", "enum": [True, False]}])


class TestBoolRejection:
    """Tests the custom _reject_bool field_validator via TypeAdapter."""

    def test_bool_rejected_as_int_default(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python([{"id": "p", "type": "int", "default": True}])

    def test_bool_rejected_as_uint_default(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python([{"id": "p", "type": "uint", "default": False}])


class TestValidatorNormalization:
    def test_dict_validation_accepted(self) -> None:
        p = _ta.validate_python([{"id": "p", "type": "float", "validation": {"gt": 0.0}}])
        assert p[0].validation is not None
        assert p[0].validation.gt == 0.0

    def test_multiple_validators(self) -> None:
        p = _ta.validate_python(
            [{"id": "p", "type": "float", "validation": {"gt": 0.0, "lt": 1.0}}]
        )
        assert p[0].validation is not None
        assert p[0].validation.gt == 0.0
        assert p[0].validation.lt == 1.0


class TestValidatorFixtures:
    def test_numeric_validators_fixture(self) -> None:
        params = _load("validators/numeric.yaml")
        assert "gain" in params
        assert "step" in params
        gain = params["gain"]
        assert gain.validation is not None
        assert gain.validation.bounds == (0.0, 10.0)

    def test_string_validators_fixture(self) -> None:
        params = _load("validators/string.yaml")
        assert "mode" in params
        mode = params["mode"]
        assert mode.validation is not None

    def test_array_validators_fixture(self) -> None:
        params = _load("validators/array.yaml")
        assert "coeffs" in params
        coeffs = params["coeffs"]
        assert coeffs.validation is not None
        assert coeffs.validation.fixed_size == 3


class TestValidatorEdgeCases:
    def test_unknown_validator_rejected(self) -> None:
        with pytest.raises(ValidationError):
            _ta.validate_python([{"id": "p", "type": "float", "validation": {"clamp": [0.0, 1.0]}}])

    def test_regex_validator_accepted(self) -> None:
        p = _ta.validate_python(
            [{"id": "p", "type": "string", "validation": {"regex": "^[a-z]+$"}}]
        )
        assert p[0].validation is not None

    def test_one_of_validator_accepted(self) -> None:
        p = _ta.validate_python(
            [{"id": "p", "type": "string", "validation": {"one-of": ["a", "b", "c"]}}]
        )
        assert p[0].validation is not None
