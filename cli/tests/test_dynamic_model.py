# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ComponentRules and the underlying component_validator builder."""

from __future__ import annotations

from pathlib import Path
from typing import Any

import pytest
from pydantic import ValidationError

from datax_rt.component import ComponentRegistry
from datax_rt.component.loader import load_component
from datax_rt.component.validation import ComponentRules
from datax_rt.schemas.v1.component.model import ComponentModel

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------


_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def _make_component(params_yaml: dict[str, Any], component_id: str = "test-comp") -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": component_id,
            "parameters": {"definitions": params_yaml},
            "build": _BUILD_MIN,
        }
    )


def _make_registry(*components: ComponentModel) -> ComponentRegistry:
    reg = ComponentRegistry()
    for c in components:
        reg.register(c)
    return reg


def _validate(comp: ComponentModel, values: dict[str, Any]) -> dict[str, Any]:
    """Convenience: validate params against a component's declared rules."""
    return ComponentRules(comp).validate(values)


# ---------------------------------------------------------------------------
# Scalar types — accepted
# ---------------------------------------------------------------------------


class TestScalarTypesAccepted:
    def test_float_param(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float", "default": 1.0}])
        assert _validate(comp, {"gain": 2.5})["gain"] == 2.5

    def test_double_param(self) -> None:
        comp = _make_component([{"id": "freq", "type": "double", "default": 440.0}])
        assert _validate(comp, {"freq": 880.0})["freq"] == 880.0

    def test_int_param(self) -> None:
        comp = _make_component([{"id": "channels", "type": "int", "default": 1}])
        assert _validate(comp, {"channels": 4})["channels"] == 4

    def test_uint_param(self) -> None:
        comp = _make_component([{"id": "size", "type": "uint", "default": 256}])
        assert _validate(comp, {"size": 512})["size"] == 512

    def test_bool_param(self) -> None:
        comp = _make_component([{"id": "enabled", "type": "bool", "default": False}])
        assert _validate(comp, {"enabled": True})["enabled"] is True

    def test_string_param(self) -> None:
        comp = _make_component([{"id": "label", "type": "string", "default": "x"}])
        assert _validate(comp, {"label": "hello"})["label"] == "hello"


# ---------------------------------------------------------------------------
# Numeric constraints
# ---------------------------------------------------------------------------


class TestNumericConstraints:
    def test_bounds_accepted(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 100.0]}}]
        )
        _validate(comp, {"vol": 50.0})

    def test_bounds_rejected_low(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 100.0]}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"vol": -1.0})

    def test_bounds_rejected_high(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 100.0]}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"vol": 101.0})

    def test_gt_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"gt": 0.0}}])
        _validate(comp, {"x": 0.001})

    def test_gt_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"gt": 0.0}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": 0.0})

    def test_lt_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"lt": 10.0}}])
        _validate(comp, {"x": 9.9})

    def test_lt_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"lt": 10.0}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": 10.0})

    def test_gt_eq_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"gt-eq": 1}}])
        _validate(comp, {"x": 1})

    def test_gt_eq_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"gt-eq": 1}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": 0})

    def test_lt_eq_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"lt-eq": 5}}])
        _validate(comp, {"x": 5})

    def test_lt_eq_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"lt-eq": 5}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": 6})

    def test_multiple_of_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"multiple-of": 8}}])
        _validate(comp, {"x": 16})

    def test_multiple_of_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int", "validation": {"multiple-of": 8}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": 7})

    def test_ne_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"ne": 0.0}}])
        _validate(comp, {"x": 1.0})

    def test_ne_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"ne": 0.0}}])
        with pytest.raises(ValidationError, match="must not equal"):
            _validate(comp, {"x": 0.0})

    def test_one_of_accepted(self) -> None:
        comp = _make_component(
            [{"id": "rate", "type": "int", "validation": {"one-of": [8000, 16000, 48000]}}]
        )
        _validate(comp, {"rate": 48000})

    def test_one_of_rejected(self) -> None:
        comp = _make_component(
            [{"id": "rate", "type": "int", "validation": {"one-of": [8000, 16000, 48000]}}]
        )
        with pytest.raises(ValidationError, match="must be one of"):
            _validate(comp, {"rate": 22050})


# ---------------------------------------------------------------------------
# Enum (numeric and string)
# ---------------------------------------------------------------------------


class TestEnum:
    def test_numeric_enum_accepted(self) -> None:
        comp = _make_component([{"id": "bits", "type": "int", "enum": [8, 16, 32]}])
        _validate(comp, {"bits": 16})

    def test_numeric_enum_rejected(self) -> None:
        comp = _make_component([{"id": "bits", "type": "int", "enum": [8, 16, 32]}])
        with pytest.raises(ValidationError):
            _validate(comp, {"bits": 24})

    def test_string_enum_accepted(self) -> None:
        comp = _make_component([{"id": "mode", "type": "string", "enum": ["mono", "stereo"]}])
        _validate(comp, {"mode": "stereo"})

    def test_string_enum_rejected(self) -> None:
        comp = _make_component([{"id": "mode", "type": "string", "enum": ["mono", "stereo"]}])
        with pytest.raises(ValidationError):
            _validate(comp, {"mode": "quadraphonic"})


# ---------------------------------------------------------------------------
# String constraints
# ---------------------------------------------------------------------------


class TestStringConstraints:
    def test_not_empty_accepted(self) -> None:
        comp = _make_component(
            [{"id": "name", "type": "string", "validation": {"not-empty": True}}]
        )
        _validate(comp, {"name": "hello"})

    def test_not_empty_rejected(self) -> None:
        comp = _make_component(
            [{"id": "name", "type": "string", "validation": {"not-empty": True}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"name": ""})

    def test_regex_accepted(self) -> None:
        comp = _make_component(
            [{"id": "code", "type": "string", "validation": {"regex": r"^[A-Z]{3}$"}}]
        )
        _validate(comp, {"code": "ABC"})

    def test_regex_rejected(self) -> None:
        comp = _make_component(
            [{"id": "code", "type": "string", "validation": {"regex": r"^[A-Z]{3}$"}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"code": "abc"})

    def test_min_length_accepted(self) -> None:
        comp = _make_component([{"id": "s", "type": "string", "validation": {"min-length": 3}}])
        _validate(comp, {"s": "abc"})

    def test_min_length_rejected(self) -> None:
        comp = _make_component([{"id": "s", "type": "string", "validation": {"min-length": 3}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"s": "ab"})

    def test_max_length_accepted(self) -> None:
        comp = _make_component([{"id": "s", "type": "string", "validation": {"max-length": 5}}])
        _validate(comp, {"s": "hello"})

    def test_max_length_rejected(self) -> None:
        comp = _make_component([{"id": "s", "type": "string", "validation": {"max-length": 5}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"s": "toolong"})

    def test_ne_rejected(self) -> None:
        comp = _make_component(
            [{"id": "name", "type": "string", "validation": {"ne": "forbidden"}}]
        )
        with pytest.raises(ValidationError, match="must not equal"):
            _validate(comp, {"name": "forbidden"})

    def test_one_of_accepted(self) -> None:
        comp = _make_component(
            [{"id": "fmt", "type": "string", "validation": {"one-of": ["i2s", "tdm", "pdm"]}}]
        )
        _validate(comp, {"fmt": "i2s"})

    def test_one_of_rejected(self) -> None:
        comp = _make_component(
            [{"id": "fmt", "type": "string", "validation": {"one-of": ["i2s", "tdm", "pdm"]}}]
        )
        with pytest.raises(ValidationError, match="must be one of"):
            _validate(comp, {"fmt": "spi"})


# ---------------------------------------------------------------------------
# Array types and constraints
# ---------------------------------------------------------------------------


class TestArrayTypes:
    def test_float_array_accepted(self) -> None:
        comp = _make_component([{"id": "coefs", "type": "float_array"}])
        assert _validate(comp, {"coefs": [1.0, 2.0]})["coefs"] == [1.0, 2.0]

    def test_int_array_accepted(self) -> None:
        comp = _make_component([{"id": "indices", "type": "int_array"}])
        assert _validate(comp, {"indices": [0, 1, 2]})["indices"] == [0, 1, 2]

    def test_bool_array_accepted(self) -> None:
        comp = _make_component([{"id": "flags", "type": "bool_array"}])
        assert _validate(comp, {"flags": [True, False, True]})["flags"] == [True, False, True]

    def test_string_array_accepted(self) -> None:
        comp = _make_component([{"id": "tags", "type": "string_array"}])
        assert _validate(comp, {"tags": ["a", "b"]})["tags"] == ["a", "b"]


class TestArrayConstraints:
    def test_not_empty_rejected(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "float_array", "validation": {"not-empty": True}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"x": []})

    def test_fixed_size_accepted(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "float_array", "validation": {"fixed-size": 3}}]
        )
        _validate(comp, {"x": [1.0, 2.0, 3.0]})

    def test_fixed_size_rejected(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "float_array", "validation": {"fixed-size": 3}}]
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"x": [1.0, 2.0]})

    def test_size_gt_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"size-gt": 1}}])
        _validate(comp, {"x": [1, 2]})

    def test_size_gt_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"size-gt": 1}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": [1]})

    def test_size_lt_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"size-lt": 5}}])
        _validate(comp, {"x": [1, 2, 3, 4]})

    def test_size_lt_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"size-lt": 5}}])
        with pytest.raises(ValidationError):
            _validate(comp, {"x": [1, 2, 3, 4, 5]})

    def test_unique_accepted(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"unique": True}}])
        _validate(comp, {"x": [1, 2, 3]})

    def test_unique_rejected(self) -> None:
        comp = _make_component([{"id": "x", "type": "int_array", "validation": {"unique": True}}])
        with pytest.raises(ValidationError, match="unique"):
            _validate(comp, {"x": [1, 2, 1]})

    def test_element_bounds_accepted(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "float_array", "validation": {"element-bounds": [0.0, 1.0]}}]
        )
        _validate(comp, {"x": [0.0, 0.5, 1.0]})

    def test_element_bounds_rejected(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "float_array", "validation": {"element-bounds": [0.0, 1.0]}}]
        )
        with pytest.raises(ValidationError, match="out of bounds"):
            _validate(comp, {"x": [0.0, 1.5]})

    def test_element_one_of_accepted(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "int_array", "validation": {"element-one-of": [1, 2, 4, 8]}}]
        )
        _validate(comp, {"x": [1, 4, 8]})

    def test_element_one_of_rejected(self) -> None:
        comp = _make_component(
            [{"id": "x", "type": "int_array", "validation": {"element-one-of": [1, 2, 4, 8]}}]
        )
        with pytest.raises(ValidationError, match="must be one of"):
            _validate(comp, {"x": [1, 3]})

    def test_subset_of_accepted(self) -> None:
        comp = _make_component(
            [{"id": "modes", "type": "string_array", "validation": {"subset-of": ["a", "b", "c"]}}]
        )
        _validate(comp, {"modes": ["a", "c"]})

    def test_subset_of_rejected(self) -> None:
        comp = _make_component(
            [{"id": "modes", "type": "string_array", "validation": {"subset-of": ["a", "b", "c"]}}]
        )
        with pytest.raises(ValidationError, match="not in the allowed set"):
            _validate(comp, {"modes": ["a", "d"]})


# ---------------------------------------------------------------------------
# Required vs optional, defaults
# ---------------------------------------------------------------------------


class TestRequiredAndDefaults:
    def test_required_missing_raises(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float", "required": True}])
        with pytest.raises(ValidationError):
            _validate(comp, {})

    def test_optional_with_default_injected(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float", "default": 1.0}])
        assert _validate(comp, {})["gain"] == 1.0

    def test_optional_no_default_is_none(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float"}])
        assert _validate(comp, {})["gain"] is None

    def test_unknown_param_raises(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float", "default": 1.0}])
        with pytest.raises(ValidationError):
            _validate(comp, {"gain": 1.0, "unknown": 99})


# ---------------------------------------------------------------------------
# Kebab-case aliasing
# ---------------------------------------------------------------------------


class TestKebabCaseAliasing:
    def test_kebab_key_in_kebab_key_out(self) -> None:
        comp = _make_component([{"id": "sample-rate", "type": "float", "default": 48000.0}])
        result = _validate(comp, {"sample-rate": 16000.0})
        assert "sample-rate" in result
        assert "sample_rate" not in result
        assert result["sample-rate"] == 16000.0

    def test_multiple_kebab_params(self) -> None:
        comp = _make_component(
            [
                {"id": "sample-rate", "type": "float", "default": 48000.0},
                {"id": "bit-depth", "type": "int", "default": 16},
            ]
        )
        result = _validate(comp, {"sample-rate": 44100.0, "bit-depth": 24})
        assert result["sample-rate"] == 44100.0
        assert result["bit-depth"] == 24


# ---------------------------------------------------------------------------
# No-parameter component
# ---------------------------------------------------------------------------


class TestNoParams:
    def test_no_parameters_block(self) -> None:
        comp = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "passthrough",
                "dataflow": {"input": ["float"], "output": ["float"]},
                "build": _BUILD_MIN,
            }
        )
        assert _validate(comp, {}) == {}

    def test_no_parameters_block_rejects_unknown(self) -> None:
        comp = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "passthrough",
                "dataflow": {"input": ["float"], "output": ["float"]},
                "build": _BUILD_MIN,
            }
        )
        with pytest.raises(ValidationError):
            _validate(comp, {"unexpected": 1})


# ---------------------------------------------------------------------------
# ComponentRules
# ---------------------------------------------------------------------------


class TestComponentRules:
    def test_validate_success(self) -> None:
        comp = _make_component([{"id": "gain-db", "type": "float", "default": 0.0}])
        result = ComponentRules(comp).validate({"gain-db": 6.0})
        assert result["gain-db"] == 6.0

    def test_validate_default_filled(self) -> None:
        comp = _make_component([{"id": "gain-db", "type": "float", "default": 0.0}])
        result = ComponentRules(comp).validate({})
        assert result["gain-db"] == 0.0

    def test_validate_invalid_param_raises_validation_error(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 1.0]}}]
        )
        with pytest.raises(ValidationError):
            ComponentRules(comp).validate({"vol": 2.0})

    def test_validate_required_missing_raises(self) -> None:
        comp = _make_component([{"id": "vol", "type": "float", "required": True}])
        with pytest.raises(ValidationError):
            ComponentRules(comp).validate({})

    def test_validate_kebab_keys_in_out(self) -> None:
        comp = _make_component([{"id": "sample-rate", "type": "float", "required": True}])
        result = ComponentRules(comp).validate({"sample-rate": 48000.0})
        assert "sample-rate" in result
        assert result["sample-rate"] == 48000.0

    def test_getitem_returns_descriptor(self) -> None:
        comp = _make_component([{"id": "gain", "type": "float", "default": 0.0}])
        reg = _make_registry(comp)
        assert reg["test-comp"] is comp

    def test_getitem_missing_raises_key_error(self) -> None:
        reg = ComponentRegistry()
        with pytest.raises(KeyError, match="missing"):
            _ = reg["missing"]


# ---------------------------------------------------------------------------
# JSON Schema visibility of one_of / enum constraints
# ---------------------------------------------------------------------------


class TestJsonSchemaEnumVisibility:
    """Verify that one_of / enum constraints appear in model_json_schema() output."""

    def _params_schema(self, comp: ComponentModel) -> dict:
        from datax_rt.component.validation import component_validator

        return component_validator(comp).model_json_schema(by_alias=True)

    def test_numeric_one_of_in_schema(self) -> None:
        comp = _make_component(
            [{"id": "rate", "type": "int", "validation": {"one-of": [8000, 16000, 48000]}}]
        )
        schema = self._params_schema(comp)
        assert schema["properties"]["rate"]["enum"] == [8000, 16000, 48000]

    def test_numeric_enum_in_schema(self) -> None:
        comp = _make_component([{"id": "bits", "type": "int", "enum": [8, 16, 32]}])
        schema = self._params_schema(comp)
        assert schema["properties"]["bits"]["enum"] == [8, 16, 32]

    def test_string_one_of_in_schema(self) -> None:
        comp = _make_component(
            [{"id": "fmt", "type": "string", "validation": {"one-of": ["i2s", "tdm", "pdm"]}}]
        )
        schema = self._params_schema(comp)
        assert schema["properties"]["fmt"]["enum"] == ["i2s", "tdm", "pdm"]

    def test_string_enum_in_schema(self) -> None:
        comp = _make_component([{"id": "mode", "type": "string", "enum": ["mono", "stereo"]}])
        schema = self._params_schema(comp)
        assert schema["properties"]["mode"]["enum"] == ["mono", "stereo"]

    def test_ne_not_in_schema(self) -> None:
        comp = _make_component([{"id": "x", "type": "float", "validation": {"ne": 0.0}}])
        schema = self._params_schema(comp)
        assert "enum" not in schema["properties"]["x"]

    def test_bounds_still_present(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 1.0]}}]
        )
        schema = self._params_schema(comp)
        prop = schema["properties"]["vol"]
        assert prop["minimum"] == 0.0
        assert prop["maximum"] == 1.0


# ---------------------------------------------------------------------------
# The shipped external node descriptor
# ---------------------------------------------------------------------------


class TestShippedExternalNode:
    def _validate_external(self, **extra: Any) -> dict[str, Any]:
        path = Path(__file__).resolve().parents[2] / "lib" / "modules" / "external_node.yaml"
        (comp,) = load_component(path)
        required = {
            "include": "algo.h",
            "sources": ["algo.c"],
            "step": "algo_step",
            "input-symbol": "algo_in",
            "output-symbol": "algo_out",
        }
        return _validate(comp, {**required, **extra})

    def test_zero_block_size_rejected(self) -> None:
        with pytest.raises(ValidationError):
            self._validate_external(**{"in-block": 0})

    def test_positive_block_size_accepted(self) -> None:
        assert self._validate_external(**{"in-block": 256})["in-block"] == 256

    def test_block_size_defaults_to_one(self) -> None:
        assert self._validate_external()["in-block"] == 1
