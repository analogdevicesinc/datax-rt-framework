# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the `datax-rt component show` CLI command."""

from __future__ import annotations

from collections.abc import Callable
from pathlib import Path

import pytest
from typer.testing import CliRunner

from datax_rt.cli import app
from datax_rt.cli.component import (
    _format_array_validation,
    _format_numeric_validation,
    _format_string_validation,
    _format_validation,
)
from datax_rt.schemas.v1.component.parameters import (
    ArrayValidation,
    FloatParamModel,
    NumericValidation,
    StringValidation,
)

FIXTURES = Path(__file__).parent / "fixtures"

runner = CliRunner()


@pytest.fixture(autouse=True)
def _clear_env(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.delenv("DATAX_RT_FRAMEWORK_ROOT", raising=False)
    monkeypatch.delenv("DXRT_EXTRA_MODULES", raising=False)


def _invoke_with_modules(
    monkeypatch: pytest.MonkeyPatch,
    args: list[str],
):
    monkeypatch.setenv("DXRT_EXTRA_MODULES", str(FIXTURES))
    return runner.invoke(app, args)


class TestComponentShowLookup:
    def test_not_found_exits_nonzero(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "nonexistent"])
        assert result.exit_code == 1
        assert "not found" in result.output

    def test_not_found_with_suggestion(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "gai"])
        assert result.exit_code == 1
        assert "Did you mean" in result.output
        assert "gain" in result.output

    def test_no_paths_provided_uses_settings(self) -> None:
        result = runner.invoke(app, ["component", "show", "gain"])
        assert result.exit_code == 1
        assert "not found" in result.output


class TestComponentShowOutput:
    def test_minimal_component(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "gain"])
        assert result.exit_code == 0
        assert "gain" in result.output
        assert "node" in result.output
        assert "process" in result.output

    def test_dataflow_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "gain"])
        assert result.exit_code == 0
        assert "Dataflow" in result.output
        assert "float" in result.output
        assert "int32_t" in result.output

    def test_source_node_role(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "sine-wave"])
        assert result.exit_code == 0
        assert "source" in result.output

    def test_parameters_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "dmic"])
        assert result.exit_code == 0
        assert "Parameters" in result.output
        assert "sample-rate" in result.output
        assert "48000.0" in result.output
        assert "ch-pair" in result.output

    def test_groups_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "dmic"])
        assert result.exit_code == 0
        assert "Groups" in result.output
        assert "Channel-pair controls" in result.output
        assert "peripheral" in result.output

    def test_mutual_exclusion_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "dmic"])
        assert result.exit_code == 0
        assert "Mutual Exclusion" in result.output

    def test_template_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "sine-wave"])
        assert result.exit_code == 0
        assert "Template" in result.output
        assert "Argument" in result.output
        assert "T" in result.output
        assert "Values" not in result.output

    def test_build_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "gain-zephyr"])
        assert result.exit_code == 0
        assert "Build" in result.output
        assert "GainNode" in result.output
        assert "gain" in result.output

    def test_description_displayed(self, monkeypatch: pytest.MonkeyPatch) -> None:
        result = _invoke_with_modules(monkeypatch, ["component", "show", "gain"])
        assert result.exit_code == 0
        assert "Basic gain/scale processing node" in result.output


class TestFormatValidation:
    def test_numeric_bounds(self) -> None:
        v = NumericValidation[float].model_validate({"bounds": [0.0, 100.0]})
        assert _format_numeric_validation(v) == "bounds=[0.0, 100.0]"

    def test_numeric_multiple_rules(self) -> None:
        v = NumericValidation[int].model_validate({"gt": 0, "lt": 10})
        result = _format_numeric_validation(v)
        assert "lt=10" in result
        assert "gt=0" in result

    def test_string_not_empty(self) -> None:
        v = StringValidation.model_validate({"not-empty": True})
        assert _format_string_validation(v) == "not-empty"

    def test_string_multiple_rules(self) -> None:
        v = StringValidation.model_validate({"min-length": 1, "max-length": 255})
        result = _format_string_validation(v)
        assert "min-length=1" in result
        assert "max-length=255" in result

    def test_array_validation(self) -> None:
        v = ArrayValidation[int].model_validate(
            {"not-empty": True, "unique": True, "fixed-size": 3}
        )
        result = _format_array_validation(v)
        assert "not-empty" in result
        assert "unique" in result
        assert "fixed-size=3" in result

    def test_format_validation_with_enum(self) -> None:
        param = FloatParamModel.model_validate(
            {"id": "x", "type": "float", "enum": [1.0, 2.0, 3.0]}
        )
        result = _format_validation(param)
        assert "enum=" in result
        assert "1.0" in result

    def test_format_validation_empty(self) -> None:
        param = FloatParamModel.model_validate({"id": "x", "type": "float"})
        assert _format_validation(param) == ""


def test_component_list_finds_package_path_node(
    monkeypatch: pytest.MonkeyPatch, tmp_path: Path, write_pkg_node: Callable[[Path], Path]
) -> None:
    write_pkg_node(tmp_path / "pkg" / "modules")
    monkeypatch.setenv("DATAX_RT_PACKAGE_PATH", str(tmp_path / "pkg"))
    result = runner.invoke(app, ["component", "list"])
    assert result.exit_code == 0
    assert "pkg-node" in result.output
