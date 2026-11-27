# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ComponentDescriptorModel schema using local fixture YAML files."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component import ComponentModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures"


def _load(name: str) -> ComponentModel:
    return ComponentModel.model_validate(load_yaml(_FIXTURES / name))


_FIXTURE_YAMLS = list(_FIXTURES.glob("*.yaml"))


@pytest.mark.parametrize("yaml_path", _FIXTURE_YAMLS, ids=lambda p: p.name)
def test_component_yaml_parses(yaml_path: Path) -> None:
    desc = ComponentModel.model_validate(load_yaml(yaml_path))
    assert desc.id
    assert desc.type
    assert desc.description


def test_process_node_role() -> None:
    desc = _load("process_node.yaml")
    assert desc.id == "gain"
    assert desc.role == "process"


def test_source_node_role() -> None:
    desc = _load("source_node.yaml")
    assert desc.role == "source"


def test_grouped_node_has_groups() -> None:
    desc = _load("grouped_node.yaml")
    assert desc.parameters is not None
    assert desc.parameters.groups is not None
    assert len(desc.parameters.groups) >= 1
    assert desc.parameters.mutual_exclusion is not None


def test_include_node_has_include() -> None:
    desc = _load("include_node.yaml")
    assert desc.include is not None
    assert desc.include[0].path


def test_template_node_arguments() -> None:
    desc = _load("template_node.yaml")
    assert desc.template is not None
    assert desc.template.arguments == ["T"]


def test_build_node_zephyr_fields() -> None:
    desc = _load("build_node.yaml")
    assert desc.build is not None
    assert desc.build.class_name == "GainNode"
    assert desc.build.cmake_module == "gain"
    assert desc.build.header == "gain_node.hpp"
    assert desc.build.zephyr is not None
    assert desc.build.zephyr.kconfig == ["CONFIG_GAIN_ENABLE=y"]
    assert desc.build.zephyr.conf == ["gain.conf"]
    assert desc.build.zephyr.overlay == ["gain.overlay"]


_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def test_invalid_type_rejected() -> None:
    with pytest.raises(ValidationError, match="input_value='operation'"):
        ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "bad-op",
                "type": "operation",
                "description": "Should fail",
                "build": _BUILD_MIN,
            }
        )


def test_template_and_include_mutually_exclusive() -> None:
    with pytest.raises(ValidationError, match="mutually exclusive"):
        ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "bad-node",
                "type": "node",
                "description": "Should fail",
                "build": _BUILD_MIN,
                "template": {"arguments": ["T"]},
                "include": [{"path": "some/path.yaml"}],
            }
        )


_BASE_TEMPLATE = {
    "version": "1.0",
    "id": "counter",
    "type": "node",
    "template": {"arguments": ["SampleType"]},
    "dataflow": {"output": ["SampleType"]},
    "build": {
        "class-name": "CounterNode<SampleType>",
        "header": "counter_node.hpp",
    },
}


class TestAliasesCrossFieldValidation:
    def test_valid_alias_accepted(self) -> None:
        m = ComponentModel.model_validate(
            {
                **_BASE_TEMPLATE,
                "template": {
                    "arguments": ["SampleType"],
                    "aliases": {"counter-float": {"SampleType": "float"}},
                },
            }
        )
        assert m.template is not None
        assert m.template.aliases is not None
        assert len(m.template.aliases) == 1

    def test_alias_unknown_arg_key_rejected(self) -> None:
        with pytest.raises(ValidationError, match="counter-float"):
            ComponentModel.model_validate(
                {
                    **_BASE_TEMPLATE,
                    "template": {
                        "arguments": ["SampleType"],
                        "aliases": {"counter-float": {"UnknownArg": "float"}},
                    },
                }
            )

    def test_alias_valid_dtype_accepted(self) -> None:
        m = ComponentModel.model_validate(
            {
                **_BASE_TEMPLATE,
                "template": {
                    "arguments": ["SampleType"],
                    "aliases": {"counter-double": {"SampleType": "double"}},
                },
            }
        )
        assert m.template is not None
        assert m.template.aliases == {"counter-double": {"SampleType": "double"}}

    def test_multiple_valid_aliases_accepted(self) -> None:
        m = ComponentModel.model_validate(
            {
                **_BASE_TEMPLATE,
                "template": {
                    "arguments": ["SampleType"],
                    "aliases": {
                        "counter-float": {"SampleType": "float"},
                        "counter-int32": {"SampleType": "int32_t"},
                        "counter-uint32": {"SampleType": "uint32_t"},
                    },
                },
            }
        )
        assert m.template is not None
        assert m.template.aliases is not None
        assert len(m.template.aliases) == 3

    def test_build_specializations_key_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ComponentModel.model_validate(
                {
                    **_BASE_TEMPLATE,
                    "build": {
                        **_BASE_TEMPLATE["build"],
                        "specializations": [{"id": "x", "args": {"SampleType": "float"}}],
                    },
                }
            )
