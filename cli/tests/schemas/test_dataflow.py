# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for DataflowModel — YAML fixtures, DTypeRef union, and role inference."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component import ComponentModel
from datax_rt.schemas.v1.component.dataflow import DataflowModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "dataflow"

_BASE = {
    "version": "1.0",
    "id": "node",
    "type": "node",
    "description": "D.",
    "build": {"class-name": "TestNode", "header": "test_node.hpp"},
}


def _load(name: str) -> DataflowModel:
    return DataflowModel.model_validate(load_yaml(_FIXTURES / name))


class TestFixtures:
    def test_source_fixture(self) -> None:
        m = _load("source.yaml")
        assert m.output == ["float"]
        assert m.input is None

    def test_sink_fixture(self) -> None:
        m = _load("sink.yaml")
        assert m.input == ["float", "int32_t"]
        assert m.output is None

    def test_process_fixture(self) -> None:
        m = _load("process.yaml")
        assert m.input == ["float", "int32_t"]
        assert m.output == ["float"]

    def test_template_ref_fixture(self) -> None:
        m = _load("template_ref.yaml")
        assert m.input == ["T"]
        assert m.output == ["T"]


class TestTemplateArgNames:
    """Tests the DTypeRef union — uppercase names are template args, not dtypes."""

    @pytest.mark.parametrize("name", ["T", "U", "TData", "MyType", "T2", "T_Data"])
    def test_uppercase_template_arg_accepted(self, name: str) -> None:
        m = DataflowModel.model_validate({"output": [name]})
        assert m.output == [name]

    @pytest.mark.parametrize("bad", ["t", "tData", "1T", "_T", "T-data"])
    def test_invalid_template_arg_rejected(self, bad: str) -> None:
        with pytest.raises(ValidationError):
            DataflowModel.model_validate({"output": [bad]})


class TestComponentRoleInference:
    """Role is a computed property on ComponentModel derived from dataflow."""

    def test_source_role(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "dataflow": {"output": ["float"]}})
        assert m.role == "source"

    def test_sink_role(self) -> None:
        m = ComponentModel.model_validate({**_BASE, "dataflow": {"input": ["float"]}})
        assert m.role == "sink"

    def test_process_role(self) -> None:
        m = ComponentModel.model_validate(
            {**_BASE, "dataflow": {"input": ["float"], "output": ["float"]}}
        )
        assert m.role == "process"

    def test_any_role_when_no_dataflow(self) -> None:
        m = ComponentModel.model_validate(_BASE)
        assert m.role == "any"
