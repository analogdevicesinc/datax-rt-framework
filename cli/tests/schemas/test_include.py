# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ParametersIncludeModel — YAML fixtures and custom validators."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component import ComponentModel
from datax_rt.schemas.v1.component.include import ParametersIncludeModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "include"

_BASE = {
    "version": "1.0",
    "id": "node",
    "type": "node",
    "description": "D.",
    "build": {"class-name": "TestNode", "header": "test_node.hpp"},
}


def _load(name: str) -> ParametersIncludeModel:
    return ParametersIncludeModel.model_validate(load_yaml(_FIXTURES / name))


class TestFixtures:
    def test_verbose_form_fixture(self) -> None:
        m = _load("verbose_form.yaml")
        assert m.path == "some/component.yaml"
        assert m.format == "component"
        assert m.allow_list is None
        assert m.block_list is None

    def test_dts_binding_fixture(self) -> None:
        m = _load("dts_binding.yaml")
        assert m.format == "dts-binding-zephyr"

    def test_allowlist_fixture(self) -> None:
        m = _load("with_allowlist.yaml")
        assert m.allow_list == ["p_float", "p_double"]
        assert m.block_list is None

    def test_blocklist_fixture(self) -> None:
        m = _load("with_blocklist.yaml")
        assert m.block_list == ["p_bool", "p_string"]
        assert m.allow_list is None


class TestFilterLists:
    """Tests the custom _allow_block_exclusive model_validator."""

    def test_allow_and_block_mutually_exclusive(self) -> None:
        with pytest.raises(ValidationError):
            ParametersIncludeModel.model_validate(
                {
                    "path": "x.yaml",
                    "allow_list": ["a"],
                    "block_list": ["b"],
                }
            )


class TestComponentIncludeField:
    """Include field on ComponentModel only accepts list[ParametersIncludeModel]."""

    def test_string_include_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "include": "some/params.yaml"})

    def test_dict_include_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate({**_BASE, "include": {"path": "some/params.yaml"}})
