# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for expand_aliases transform."""

from __future__ import annotations

import pytest

from datax_rt.component.pipeline import expand_aliases
from datax_rt.schemas.v1.component.model import ComponentModel

_BASE = {
    "version": "1.0",
    "id": "counter",
    "type": "node",
    "template": {
        "arguments": ["SampleType"],
        "aliases": {
            "counter-float": {"SampleType": "float"},
            "counter-int32": {"SampleType": "int32_t"},
        },
    },
    "dataflow": {"output": ["SampleType"]},
    "build": {
        "class-name": "CounterNode<SampleType>",
        "header": "counter_node.hpp",
    },
}


def _make(data: dict) -> ComponentModel:
    return ComponentModel.model_validate(data)


_CTX: dict[str, object] = {}


class TestExpandAliases:
    def test_only_alias_derived_models_emitted(self) -> None:
        # expand_aliases emits exactly one model per declared alias — never an
        # unresolved base model (which would have all aliases still present).
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        assert len(result) == 2
        for m in result:
            assert m.template is not None
            assert m.template.aliases is not None
            assert len(m.template.aliases) == 1

    def test_no_aliases_passes_through(self) -> None:
        base = _make(
            {
                "version": "1.0",
                "id": "gain",
                "type": "node",
                "dataflow": {"input": ["float"], "output": ["float"]},
                "build": {"class-name": "GainNode", "header": "gain_node.hpp"},
            }
        )
        result = expand_aliases(base, ctx=_CTX)
        assert len(result) == 1
        assert result[0].id == "gain"

    def test_derived_base_id_is_original(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        assert all(m.id == "counter" for m in result)

    def test_derived_carries_single_alias_entry(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        for derived in result:
            assert derived.template is not None
            assert derived.template.aliases is not None
            assert len(derived.template.aliases) == 1

    def test_alias_keys_match_declared_aliases(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        alias_keys = {next(iter(m.template.aliases)) for m in result}  # type: ignore[union-attr]
        assert alias_keys == {"counter-float", "counter-int32"}

    def test_dataflow_output_substituted(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        float_model = next(
            m
            for m in result
            if next(iter(m.template.aliases)) == "counter-float"  # type: ignore[union-attr]
        )
        assert float_model.dataflow is not None
        assert float_model.dataflow.output == ["float"]

    def test_dataflow_input_and_output_both_substituted(self) -> None:
        base = _make(
            {
                "version": "1.0",
                "id": "process",
                "type": "node",
                "template": {
                    "arguments": ["T"],
                    "aliases": {"process-float": {"T": "float"}},
                },
                "dataflow": {"input": ["T"], "output": ["T"]},
                "build": {"class-name": "ProcessNode<T>", "header": "process_node.hpp"},
            }
        )
        result = expand_aliases(base, ctx=_CTX)
        assert len(result) == 1
        assert result[0].dataflow is not None
        assert result[0].dataflow.input == ["float"]
        assert result[0].dataflow.output == ["float"]

    def test_derived_copies_build(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        for derived in result:
            assert derived.build is not None
            assert derived.build.header == "counter_node.hpp"

    def test_derived_copies_parameters(self) -> None:
        data = {
            **_BASE,
            "parameters": {"definitions": [{"id": "gain-factor", "type": "float", "default": 1.0}]},
        }
        base = _make(data)
        result = expand_aliases(base, ctx=_CTX)
        for derived in result:
            assert derived.parameters is not None
            assert derived.parameters.definitions is not None
            assert derived.parameters.definitions[0].id == "gain-factor"

    def test_template_arguments_preserved_on_derived(self) -> None:
        base = _make(_BASE)
        result = expand_aliases(base, ctx=_CTX)
        for derived in result:
            assert derived.template is not None
            assert derived.template.arguments == ["SampleType"]
