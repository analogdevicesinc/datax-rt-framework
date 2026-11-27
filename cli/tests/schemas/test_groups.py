# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for parameter groups and mutual_exclusion — custom model_validators."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import TypeAdapter, ValidationError

from datax_rt.schemas.v1.component import ComponentModel
from datax_rt.schemas.v1.component.parameters import ParameterGroupEntryModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "groups"

_BASE = {
    "version": "1.0",
    "id": "node",
    "type": "node",
    "description": "D.",
    "build": {"class-name": "TestNode", "header": "test_node.hpp"},
}

_groups_adapter: TypeAdapter[list[ParameterGroupEntryModel]] = TypeAdapter(
    list[ParameterGroupEntryModel]
)


def _load_groups(name: str) -> list[ParameterGroupEntryModel]:
    return _groups_adapter.validate_python(load_yaml(_FIXTURES / name))


class TestFixtures:
    def test_basic_fixture(self) -> None:
        groups = _load_groups("basic.yaml")
        assert len(groups) == 1
        assert groups[0].id == "audio"

    def test_with_exclusion_fixture(self) -> None:
        groups = _load_groups("with_exclusion.yaml")
        assert len(groups) == 2
        ids = {g.id for g in groups}
        assert ids == {"ch-pair", "peripheral"}


class TestParameterGroupEntryModel:
    def test_empty_params_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ParameterGroupEntryModel.model_validate({"id": "g", "params": []})


class TestComponentGroupsIntegration:
    """Tests custom model_validators for groups/mutual_exclusion on ComponentModel."""

    def test_groups_accepted(self) -> None:
        m = ComponentModel.model_validate(
            {
                **_BASE,
                "parameters": {
                    "definitions": [{"id": "gain", "type": "float"}],
                    "groups": [
                        {"id": "dsp", "params": ["gain"]},
                    ],
                },
            }
        )
        assert m.parameters is not None
        assert m.parameters.groups is not None
        assert m.parameters.groups[0].id == "dsp"

    def test_mutual_exclusion_accepted(self) -> None:
        m = ComponentModel.model_validate(
            {
                **_BASE,
                "parameters": {
                    "definitions": [
                        {"id": "gain", "type": "float"},
                        {"id": "offset", "type": "float"},
                    ],
                    "groups": [
                        {"id": "a", "params": ["gain"]},
                        {"id": "b", "params": ["offset"]},
                    ],
                    "mutual-exclusion": [["a", "b"]],
                },
            }
        )
        assert m.parameters is not None
        assert m.parameters.mutual_exclusion == [["a", "b"]]

    def test_duplicate_param_in_two_groups_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate(
                {
                    **_BASE,
                    "parameters": {
                        "definitions": [{"id": "gain", "type": "float"}],
                        "groups": [
                            {"id": "a", "params": ["gain"]},
                            {"id": "b", "params": ["gain"]},
                        ],
                    },
                }
            )

    def test_mutual_exclusion_references_unknown_group_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate(
                {
                    **_BASE,
                    "parameters": {
                        "definitions": [{"id": "gain", "type": "float"}],
                        "groups": [
                            {"id": "a", "params": ["gain"]},
                        ],
                        "mutual-exclusion": [["a", "nonexistent"]],
                    },
                }
            )

    def test_empty_mutual_exclusion_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate(
                {
                    **_BASE,
                    "parameters": {
                        "definitions": [{"id": "gain", "type": "float"}],
                        "groups": [
                            {"id": "a", "params": ["gain"]},
                        ],
                        "mutual-exclusion": [],
                    },
                }
            )

    def test_mutual_exclusion_without_groups_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate(
                {
                    **_BASE,
                    "parameters": {
                        "definitions": [{"id": "gain", "type": "float"}],
                        "mutual-exclusion": [["a", "b"]],
                    },
                }
            )
