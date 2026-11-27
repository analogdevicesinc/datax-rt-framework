# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for BuildModel — YAML fixtures and Kconfig constraints."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.component.build import (
    BuildModel,
    ZephyrIntegrationModel,
)
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "component" / "build"


def _load(name: str) -> BuildModel:
    return BuildModel.model_validate(load_yaml(_FIXTURES / name))


class TestFixtures:
    def test_minimal_fixture(self) -> None:
        m = _load("minimal.yaml")
        assert m.class_name == "GainNode"
        assert m.cmake_module is None
        assert m.header == "gain_node.hpp"
        assert m.zephyr is None

    def test_zephyr_full_fixture(self) -> None:
        m = _load("zephyr_full.yaml")
        assert m.class_name == "GainNode"
        assert m.cmake_module == "gain"
        assert m.header == "gain_node.hpp"
        assert m.zephyr is not None
        assert m.zephyr.kconfig == ["CONFIG_GAIN_ENABLE=y", "CONFIG_DSP_PIPELINE=1"]
        assert m.zephyr.conf == ["gain.conf"]
        assert m.zephyr.overlay == ["gain.overlay"]


class TestKconfigConstraint:
    """Tests the domain-specific _KconfigEntry regex: ^CONFIG_[A-Z_0-9]+=."""

    def test_valid_kconfig_entry(self) -> None:
        m = ZephyrIntegrationModel.model_validate({"kconfig": ["CONFIG_FOO=y"]})
        assert m.kconfig == ["CONFIG_FOO=y"]

    def test_kconfig_with_value(self) -> None:
        m = ZephyrIntegrationModel.model_validate({"kconfig": ["CONFIG_BUFFER_SIZE=256"]})
        assert m.kconfig == ["CONFIG_BUFFER_SIZE=256"]

    def test_kconfig_without_config_prefix_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ZephyrIntegrationModel.model_validate({"kconfig": ["FOO=y"]})

    def test_kconfig_without_value_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ZephyrIntegrationModel.model_validate({"kconfig": ["CONFIG_FOO"]})

    def test_kconfig_lowercase_rejected(self) -> None:
        with pytest.raises(ValidationError):
            ZephyrIntegrationModel.model_validate({"kconfig": ["config_foo=y"]})


class TestBuildModelInline:
    def test_class_name_optional(self) -> None:
        m = BuildModel.model_validate({})
        assert m.class_name is None

    def test_cmake_module_optional(self) -> None:
        m = BuildModel.model_validate({"class-name": "FooNode", "header": "foo_node.hpp"})
        assert m.cmake_module is None

    def test_header_optional(self) -> None:
        m = BuildModel.model_validate({"class-name": "FooNode"})
        assert m.header is None

    def test_zephyr_block_nested(self) -> None:
        m = BuildModel.model_validate(
            {
                "class-name": "GainNode",
                "header": "gain_node.hpp",
                "zephyr": {"kconfig": ["CONFIG_NET_TCP=y"]},
            }
        )
        assert m.zephyr is not None
        assert m.zephyr.kconfig == ["CONFIG_NET_TCP=y"]

    def test_unknown_field_rejected(self) -> None:
        with pytest.raises(ValidationError):
            BuildModel.model_validate({"class-name": "X", "header": "x.hpp", "sources": ["x.cpp"]})
