# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for ComponentRegistry."""

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.component import ComponentRegistry, load_registry
from datax_rt.schemas.v1.component.model import ComponentModel

_FIXTURES = Path(__file__).parent / "fixtures"


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------


_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def _make_source() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "sine-source",
            "dataflow": {"output": ["float"]},
            "build": _BUILD_MIN,
        }
    )


def _make_process() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "gain",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "build": _BUILD_MIN,
        }
    )


def _make_sink() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "audio-out",
            "dataflow": {"input": ["float"]},
            "build": _BUILD_MIN,
        }
    )


# ---------------------------------------------------------------------------
# ComponentRegistry tests
# ---------------------------------------------------------------------------


class TestComponentRegistry:
    @pytest.fixture(autouse=True)
    def _clear_dxrt_env(self, monkeypatch: pytest.MonkeyPatch) -> None:
        monkeypatch.delenv("DATAX_RT_FRAMEWORK_ROOT", raising=False)
        monkeypatch.delenv("DXRT_EXTRA_MODULES", raising=False)

    def test_register_and_lookup(self) -> None:
        reg = ComponentRegistry()
        desc = _make_source()
        reg.register(desc)
        assert reg.get("sine-source") is desc

    def test_register_duplicate_warns_and_skips(self, caplog: pytest.LogCaptureFixture) -> None:
        import logging

        reg = ComponentRegistry()
        reg.register(_make_source())
        with caplog.at_level(logging.WARNING, logger="datax_rt.component.registry"):
            reg.register(_make_source())
        assert len(reg) == 1
        assert "already registered" in caplog.text

    def test_lookup_missing_returns_none(self) -> None:
        assert ComponentRegistry().get("nonexistent") is None

    def test_contains(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_source())
        assert "sine-source" in reg
        assert "missing" not in reg

    def test_source_path_stored(self, tmp_path: Path) -> None:
        reg = ComponentRegistry()
        fake_path = tmp_path / "sine_node.yaml"
        fake_path.touch()
        reg.register(_make_source(), source_file=fake_path)
        assert reg.get_source_path("sine-source") == fake_path

    def test_source_path_none_when_not_provided(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_source())
        assert reg.get_source_path("sine-source") is None

    def test_suggest_fuzzy_match(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_process())  # "gain"
        assert "gain" in reg.suggest("gai")

    def test_suggest_no_match(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_source())
        assert reg.suggest("zzzzz") == []

    def test_names_frozenset(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_source())
        reg.register(_make_sink())
        assert reg.components == frozenset({"sine-source", "audio-out"})

    def test_suggest_close_match(self) -> None:
        reg = ComponentRegistry()
        reg.register(_make_process())
        assert "gain" in reg.suggest("gaon")

    def test_load_registry_filters_non_component_yaml(self, tmp_path: Path) -> None:
        valid = tmp_path / "gain.yaml"
        valid.write_text(
            'version: "1.0"\nid: gain\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\n'
        )
        invalid = tmp_path / "notes.yaml"
        invalid.write_text("name: docs\ntype: something-else\n")

        reg = load_registry([tmp_path], with_framework_modules=False)
        assert "gain" in reg
        assert len(reg) == 1

    # -----------------------------------------------------------------------
    # load_registry() tests
    # -----------------------------------------------------------------------

    def test_load_from_directory(self, tmp_path: Path) -> None:
        (tmp_path / "source_node.yaml").write_text(
            'version: "1.0"\nid: sine-source\ntype: node\ndataflow:\n  output: [float]\nbuild:\n  class-name: SineSourceNode\n  header: sine_source_node.hpp\n'
        )
        (tmp_path / "process_node.yaml").write_text(
            'version: "1.0"\nid: gain\ntype: node\ndataflow:\n  input: [float]\n  output: [float]\nbuild:\n  class-name: GainNode\n  header: gain_node.hpp\n'
        )
        reg = load_registry([tmp_path])
        assert "sine-source" in reg
        assert "gain" in reg

    def test_load_raises_on_nonexistent_path(self) -> None:
        with pytest.raises(FileNotFoundError):
            load_registry([Path("/nonexistent/path/that/does/not/exist")])

    def test_load_registry_ignores_missing_env_module_path(
        self,
        tmp_path: Path,
        monkeypatch: pytest.MonkeyPatch,
        caplog: pytest.LogCaptureFixture,
    ) -> None:
        yaml_file = tmp_path / "env_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\nid: env-comp\ntype: node\ndataflow:\n  output: [float]\nbuild:\n  class-name: EnvCompNode\n  header: env_comp_node.hpp\n'
        )
        monkeypatch.setenv("DXRT_EXTRA_MODULES", str(tmp_path / "missing-extra-modules"))

        import logging

        with caplog.at_level(logging.WARNING, logger="datax_rt.component.loader"):
            reg = load_registry([yaml_file])

        assert "env-comp" in reg
        assert "Skipping missing module search path" in caplog.text

    def test_load_single_file(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "single_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\nid: single-comp\ntype: node\ndataflow:\n  output: [float]\nbuild:\n  class-name: SingleCompNode\n  header: single_comp_node.hpp\n'
        )
        reg = load_registry([yaml_file])
        assert "single-comp" in reg
        assert reg.get_source_path("single-comp") == yaml_file.resolve()

    def test_load_deduplicates_overlapping_paths(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "dedup_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\nid: dedup-comp\ntype: node\ndataflow:\n  output: [float]\nbuild:\n  class-name: DedupNode\n  header: dedup_node.hpp\n'
        )
        # Pass the same path twice (as file and parent directory)
        reg = load_registry([yaml_file, tmp_path])
        assert "dedup-comp" in reg
        assert len({d.id for d in reg if d.id == "dedup-comp"}) == 1

    def test_load_source_path_is_absolute(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "abs_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\nid: abs-comp\ntype: node\ndataflow:\n  output: [float]\nbuild:\n  class-name: AbsNode\n  header: abs_node.hpp\n'
        )
        reg = load_registry([yaml_file])
        src = reg.get_source_path("abs-comp")
        assert src is not None
        assert src.is_absolute()

    def test_load_expands_aliases(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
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
            "build:\n"
            "  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
        )
        reg = load_registry([yaml_file])
        assert "counter-float" in reg
        assert "counter-int32" in reg
        assert "counter" not in reg
        assert len(reg) == 2

    def test_load_alias_source_path_matches_yaml(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\n'
            "id: counter\n"
            "type: node\n"
            "template:\n"
            "  arguments: [SampleType]\n"
            "  aliases:\n"
            "    counter-float:\n"
            "      SampleType: float\n"
            "dataflow:\n"
            "  output: [SampleType]\n"
            "build:\n"
            "  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
            "\n"
        )
        reg = load_registry([yaml_file])
        derived_path = reg.get_source_path("counter-float")
        assert derived_path is not None
        assert derived_path == yaml_file.resolve()

    def test_load_alias_dataflow_resolved(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\n'
            "id: counter\n"
            "type: node\n"
            "template:\n"
            "  arguments: [SampleType]\n"
            "  aliases:\n"
            "    counter-float:\n"
            "      SampleType: float\n"
            "dataflow:\n"
            "  output: [SampleType]\n"
            "build:\n"
            "  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
            "\n"
        )
        reg = load_registry([yaml_file])
        derived = reg.get("counter-float")
        assert derived is not None
        assert derived.dataflow is not None
        assert derived.dataflow.output == ["float"]

    def test_get_class_name_explicit_override(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\n'
            "id: counter\n"
            "type: node\n"
            "template:\n"
            "  arguments: [SampleType]\n"
            "  aliases:\n"
            "    counter-float:\n"
            "      SampleType: float\n"
            "dataflow:\n"
            "  output: [SampleType]\n"
            "build:\n"
            "  class-name: CounterNodeCustom<SampleType>\n"
            "  header: counter_node.hpp\n"
        )
        reg = load_registry([yaml_file])
        descriptor = reg.get("counter-float")
        assert descriptor is not None
        assert descriptor.build is not None
        assert descriptor.build.class_name == "CounterNodeCustom<float>"

    def test_load_alias_resolves_int16(self, tmp_path: Path) -> None:
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
            'version: "1.0"\n'
            "id: counter\n"
            "type: node\n"
            "template:\n"
            "  arguments: [SampleType]\n"
            "  aliases:\n"
            "    counter-int16:\n"
            "      SampleType: int16_t\n"
            "dataflow:\n"
            "  output: [SampleType]\n"
            "build:\n"
            "  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
        )
        reg = load_registry([yaml_file])
        descriptor = reg.get("counter-int16")
        assert descriptor is not None
        assert descriptor.build is not None
        assert descriptor.build.class_name == "CounterNode<int16_t>"
        assert descriptor.dataflow is not None
        assert descriptor.dataflow.output == ["int16_t"]


class TestRegistryAliasRegistration:
    """Registry behaviour when components are registered with an alias."""

    def _make_alias_model(self) -> ComponentModel:
        return ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "counter",
                "type": "node",
                "template": {
                    "arguments": ["SampleType"],
                    "aliases": {"counter-float": {"SampleType": "float"}},
                },
                "dataflow": {"output": ["float"]},
                "build": {
                    "class-name": "CounterNode<SampleType>",
                    "header": "counter_node.hpp",
                },
            }
        )

    def test_register_stores_under_alias_key(self) -> None:
        reg = ComponentRegistry()
        model = self._make_alias_model()
        reg.register(model)
        assert "counter-float" in reg

    def test_base_id_not_registered(self) -> None:
        reg = ComponentRegistry()
        model = self._make_alias_model()
        reg.register(model)
        assert "counter" not in reg

    def test_model_id_is_base_for_alias(self) -> None:
        reg = ComponentRegistry()
        model = self._make_alias_model()
        reg.register(model)
        retrieved = reg.get("counter-float")
        assert retrieved is not None
        assert retrieved.id == "counter"

    def test_plain_component_id_is_its_own_key(self) -> None:
        reg = ComponentRegistry()
        plain = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "gain",
                "dataflow": {"input": ["float"], "output": ["float"]},
                "build": _BUILD_MIN,
            }
        )
        reg.register(plain)
        retrieved = reg.get("gain")
        assert retrieved is not None
        assert retrieved.id == "gain"

    def test_load_registry_registers_aliases_not_base(
        self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch
    ) -> None:
        monkeypatch.delenv("DATAX_RT_FRAMEWORK_ROOT", raising=False)
        monkeypatch.delenv("DXRT_EXTRA_MODULES", raising=False)
        yaml_file = tmp_path / "counter_node.yaml"
        yaml_file.write_text(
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
            "build:\n"
            "  class-name: CounterNode<SampleType>\n  header: counter_node.hpp\n"
            "\n"
        )
        reg = load_registry([yaml_file])
        assert "counter-float" in reg
        assert "counter-int32" in reg
        assert "counter" not in reg
        assert len(reg) == 2
