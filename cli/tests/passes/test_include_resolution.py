# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the include resolution transform pass."""

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.component.pipeline import run_pipeline
from datax_rt.schemas.v1.component import ComponentModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "resolution"


def _load(name: str) -> ComponentModel:
    return ComponentModel.model_validate(load_yaml(_FIXTURES / name))


def _resolve(name: str) -> ComponentModel:
    path = _FIXTURES / name
    model = ComponentModel.model_validate(load_yaml(path))
    return run_pipeline(model, {"source_path": path})[0]


def _ids(model: ComponentModel) -> list[str]:
    if not model.parameters or not model.parameters.definitions:
        return []
    return [p.id for p in model.parameters.definitions]


# ---------------------------------------------------------------------------
# Passthrough
# ---------------------------------------------------------------------------


def test_no_include_returns_model_unchanged() -> None:
    model = _load("base_node.yaml")
    result = run_pipeline(model, {})[0]
    assert result.include is None


# ---------------------------------------------------------------------------
# Basic merge
# ---------------------------------------------------------------------------


def test_basic_merge_inherits_all_base_params() -> None:
    result = _resolve("child_node.yaml")
    assert result.include is None
    ids = _ids(result)
    assert "sample-rate" in ids
    assert "gain" in ids
    assert "mode" in ids


def test_inherited_params_come_before_own_params() -> None:
    result = _resolve("child_node.yaml")
    ids = _ids(result)
    assert ids.index("sample-rate") < ids.index("mode")
    assert ids.index("gain") < ids.index("mode")


# ---------------------------------------------------------------------------
# Filtering
# ---------------------------------------------------------------------------


def test_allow_list_keeps_only_listed_params() -> None:
    result = _resolve("child_allowlist.yaml")
    ids = _ids(result)
    assert ids == ["gain"]


def test_block_list_removes_listed_params() -> None:
    result = _resolve("child_blocklist.yaml")
    ids = _ids(result)
    assert "gain" not in ids
    assert "sample-rate" in ids


# ---------------------------------------------------------------------------
# Transitive (chained) includes
# ---------------------------------------------------------------------------


def test_transitive_include_resolves_grandparent_params() -> None:
    result = _resolve("chain_a.yaml")
    assert result.include is None
    ids = _ids(result)
    assert "sample-rate" in ids
    assert "gain" in ids
    assert "mid-param" in ids


def test_transitive_order_grandparent_before_parent() -> None:
    result = _resolve("chain_a.yaml")
    ids = _ids(result)
    assert ids.index("sample-rate") < ids.index("mid-param")


# ---------------------------------------------------------------------------
# Multi-include
# ---------------------------------------------------------------------------


def test_multi_include_merges_all_sources() -> None:
    result = _resolve("multi_child.yaml")
    ids = _ids(result)
    assert "x" in ids
    assert "y" in ids
    assert "z" in ids


def test_multi_include_conflict_raises() -> None:
    path = _FIXTURES / "multi_conflict.yaml"
    model = ComponentModel.model_validate(load_yaml(path))
    with pytest.raises(ValueError, match="'x'"):
        run_pipeline(model, {"source_path": path})


# ---------------------------------------------------------------------------
# Error cases
# ---------------------------------------------------------------------------


def test_circular_include_raises() -> None:
    path = _FIXTURES / "circular_a.yaml"
    model = ComponentModel.model_validate(load_yaml(path))
    with pytest.raises(ValueError, match="Circular include"):
        run_pipeline(model, {"source_path": path})


def test_local_param_conflicts_with_inherited_raises() -> None:
    path = _FIXTURES / "conflict_local.yaml"
    model = ComponentModel.model_validate(load_yaml(path))
    with pytest.raises(ValueError, match="'sample-rate'"):
        run_pipeline(model, {"source_path": path})


# ---------------------------------------------------------------------------
# DTS binding format
# ---------------------------------------------------------------------------


def test_dts_parse_produces_parameter_definitions() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    ids = [p.id for p in params]
    assert "cfg-mode" in ids
    assert "sample-count" in ids
    assert "enable-feature" in ids
    assert "raw-samples" in ids
    assert "channel-names" in ids


def test_dts_string_with_enum_maps_to_string_param_with_enum() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.schemas.v1.component.parameters import StringParamModel

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    mode = next(p for p in params if p.id == "cfg-mode")
    assert isinstance(mode, StringParamModel)
    assert mode.enum == ["fast", "slow", "auto"]


def test_dts_int_maps_to_int_param() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.schemas.v1.component.parameters import IntParamModel

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    count = next(p for p in params if p.id == "sample-count")
    assert isinstance(count, IntParamModel)
    assert count.required is True


def test_dts_boolean_maps_to_bool_param() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.schemas.v1.component.parameters import BoolParamModel

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    feat = next(p for p in params if p.id == "enable-feature")
    assert isinstance(feat, BoolParamModel)


def test_dts_array_maps_to_uint_array_param() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.schemas.v1.component.parameters import UintArrayParamModel

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    raw_samples = next(p for p in params if p.id == "raw-samples")
    assert isinstance(raw_samples, UintArrayParamModel)


def test_dts_string_array_maps_to_string_array_param() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters
    from datax_rt.schemas.v1.component.parameters import StringArrayParamModel

    raw = load_yaml(_FIXTURES / "dts_example.yaml")
    params = translate_dts_to_parameters(raw, "<test>")
    channels = next(p for p in params if p.id == "channel-names")
    assert isinstance(channels, StringArrayParamModel)


def test_dts_unknown_type_raises() -> None:
    from datax_rt.component.dts_binding_zephyr import translate_dts_to_parameters

    raw = {"properties": {"my-prop": {"type": "uint64", "description": "unsupported"}}}
    with pytest.raises(ValueError, match="Unknown DTS property type"):
        translate_dts_to_parameters(raw, "<test>")
