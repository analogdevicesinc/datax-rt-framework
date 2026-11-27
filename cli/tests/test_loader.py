# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for component/loader.py and ComponentRegistry.load()."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.component import ComponentRegistry
from datax_rt.component.loader import load_component
from datax_rt.schemas.v1.component.model import ComponentModel

_SIMPLE_YAML = (
    'version: "1.0"\nid: gain\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\n'
    "build:\n  class-name: GainNode\n  header: gain_node.hpp\n"
)

_SIMPLE_YAML_NO_HEADER = (
    'version: "1.0"\nid: gain\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\n'
    "build:\n  class-name: GainNode\n"
)

_SIMPLE_YAML_BUILD_DEFAULTS = (
    'version: "1.0"\nid: gain-test\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\n'
    "build: {}\n"
)

_SIMPLE_YAML_NO_BUILD = (
    'version: "1.0"\nid: gain-test\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\n'
)

_TEMPLATE_YAML = (
    'version: "1.0"\n'
    "id: counter\n"
    "type: node\n"
    "template:\n"
    "  arguments: [SampleType]\n"
    "  aliases:\n"
    "    counter-float:\n"
    "      SampleType: float\n"
    "    counter-int32:\n"
    "      SampleType: int32_t\n"
    "dataflow:\n"
    "  output: [SampleType]\n"
    "build:\n  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
)


class TestLoadComponent:
    def test_simple_component_returns_one_model(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML)
        result = load_component(p)
        assert len(result) == 1
        assert isinstance(result[0], ComponentModel)

    def test_simple_component_id_correct(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML)
        result = load_component(p)
        assert result[0].id == "gain"

    def test_missing_header_defaults_from_descriptor_filename(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML_NO_HEADER)
        result = load_component(p)
        assert result[0].build.header == "gain.hpp"

    def test_missing_build_names_default_from_component_id_and_type(self, tmp_path: Path) -> None:
        p = tmp_path / "gain-test.yaml"
        p.write_text(_SIMPLE_YAML_BUILD_DEFAULTS)
        result = load_component(p)
        assert result[0].build.class_name == "GainTestNode"
        assert result[0].build.cmake_module == "gain_test"
        assert result[0].build.header == "gain-test.hpp"

    def test_missing_build_block_defaults_from_component_id_type_and_filename(
        self, tmp_path: Path
    ) -> None:
        p = tmp_path / "gain-test.yaml"
        p.write_text(_SIMPLE_YAML_NO_BUILD)
        result = load_component(p)
        assert result[0].build.class_name == "GainTestNode"
        assert result[0].build.cmake_module == "gain_test"
        assert result[0].build.header == "gain-test.hpp"

    def test_template_component_returns_aliases_only(self, tmp_path: Path) -> None:
        p = tmp_path / "counter.yaml"
        p.write_text(_TEMPLATE_YAML)
        result = load_component(p)
        assert len(result) == 2

    def test_template_component_each_result_has_single_alias(self, tmp_path: Path) -> None:
        # Derived models retain the base id but each carries exactly one alias entry.
        p = tmp_path / "counter.yaml"
        p.write_text(_TEMPLATE_YAML)
        result = load_component(p)
        for m in result:
            assert m.template is not None
            assert m.template.aliases is not None
            assert len(m.template.aliases) == 1

    def test_invalid_yaml_raises_validation_error(self, tmp_path: Path) -> None:
        p = tmp_path / "bad.yaml"
        p.write_text("id: 123\n")  # id must be a string matching ID pattern
        with pytest.raises(ValidationError):
            load_component(p)

    def test_nonexistent_file_raises(self, tmp_path: Path) -> None:
        with pytest.raises(FileNotFoundError):
            load_component(tmp_path / "missing.yaml")


class TestRegistryLoad:
    def test_load_simple_registers_component(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML)
        reg = ComponentRegistry()
        reg.load(p)
        assert "gain" in reg

    def test_load_returns_registered_models(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML)
        reg = ComponentRegistry()
        result = reg.load(p)
        assert len(result) == 1
        assert result[0].id == "gain"

    def test_load_template_registers_aliases(self, tmp_path: Path) -> None:
        p = tmp_path / "counter.yaml"
        p.write_text(_TEMPLATE_YAML)
        reg = ComponentRegistry()
        reg.load(p)
        assert "counter-float" in reg
        assert "counter-int32" in reg
        assert "counter" not in reg

    def test_load_sets_source_path(self, tmp_path: Path) -> None:
        p = tmp_path / "gain.yaml"
        p.write_text(_SIMPLE_YAML)
        reg = ComponentRegistry()
        reg.load(p)
        assert reg.get_source_path("gain") == p.resolve()

    def test_load_invalid_raises_validation_error(self, tmp_path: Path) -> None:
        p = tmp_path / "bad.yaml"
        p.write_text("id: 123\n")  # id must be a string matching ID pattern
        reg = ComponentRegistry()
        with pytest.raises(ValidationError):
            reg.load(p)
