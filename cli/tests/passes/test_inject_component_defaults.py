# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for inject_component_defaults pass."""

from __future__ import annotations

from datax_rt.chain.passes import inject_chain_parameters, inject_component_defaults
from datax_rt.component import ComponentRegistry
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel

_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def _component_with_defaults() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "gain-node",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "parameters": {
                "definitions": [
                    {"id": "gain-db", "type": "float", "default": 0.0},
                    {"id": "sample-rate", "type": "float", "default": 48000.0},
                ]
            },
            "build": _BUILD_MIN,
        }
    )


def _component_required_no_default() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "filter-node",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "parameters": {
                "definitions": [
                    {"id": "cutoff", "type": "float", "required": True},
                    {"id": "order", "type": "int", "default": 4},
                ]
            },
            "build": _BUILD_MIN,
        }
    )


def _component_no_params() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "passthrough",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "build": _BUILD_MIN,
        }
    )


def _registry() -> ComponentRegistry:
    reg = ComponentRegistry()
    reg.register(_component_with_defaults())
    reg.register(_component_required_no_default())
    reg.register(_component_no_params())
    return reg


def _chain(nodes: list[dict], chain_params: dict | None = None) -> SignalChainModel:
    chain_data: dict = {"id": "main", "target": "dsp", "nodes": nodes}
    if chain_params is not None:
        chain_data["parameters"] = chain_params
    return SignalChainModel.model_validate(
        {
            "version": "1.0",
            "name": "test-app",
            "platform": "zephyr",
            "targets": [{"id": "dsp", "role": "parent", "target": "board/soc/sub"}],
            "chains": [chain_data],
        }
    )


class TestInjectComponentDefaults:
    def test_defaults_injected_when_no_node_params(self) -> None:
        model = _chain([{"id": "gain-node"}])
        result = inject_component_defaults(model, registry=_registry())
        params = result.chains[0].nodes[0].parameters
        assert params == {"gain-db": 0.0, "sample-rate": 48000.0}

    def test_node_params_win_over_defaults(self) -> None:
        model = _chain([{"id": "gain-node", "parameters": {"gain-db": 12.0}}])
        result = inject_component_defaults(model, registry=_registry())
        params = result.chains[0].nodes[0].parameters
        assert params["gain-db"] == 12.0
        assert params["sample-rate"] == 48000.0

    def test_only_params_with_defaults_injected(self) -> None:
        # 'cutoff' has no default — only 'order' should be injected
        model = _chain([{"id": "filter-node"}])
        result = inject_component_defaults(model, registry=_registry())
        params = result.chains[0].nodes[0].parameters
        assert params == {"order": 4}
        assert "cutoff" not in params

    def test_no_params_component_unchanged(self) -> None:
        model = _chain([{"id": "passthrough"}])
        result = inject_component_defaults(model, registry=_registry())
        assert result is model

    def test_chain_params_win_over_defaults(self) -> None:
        # pipeline order: chain params merged first, then defaults fill remaining gaps
        model = _chain(
            [{"id": "gain-node"}],
            chain_params={"gain-db": 6.0},
        )
        reg = _registry()
        model = inject_chain_parameters(model, registry=reg)
        model = inject_component_defaults(model, registry=reg)
        params = model.chains[0].nodes[0].parameters
        assert params["gain-db"] == 6.0
        assert params["sample-rate"] == 48000.0

    def test_node_params_win_over_chain_and_defaults(self) -> None:
        model = _chain(
            [{"id": "gain-node", "parameters": {"gain-db": 3.0}}],
            chain_params={"gain-db": 6.0, "sample-rate": 44100.0},
        )
        reg = _registry()
        model = inject_chain_parameters(model, registry=reg)
        model = inject_component_defaults(model, registry=reg)
        params = model.chains[0].nodes[0].parameters
        assert params["gain-db"] == 3.0
        assert params["sample-rate"] == 44100.0

    def test_multiple_nodes_each_receive_own_defaults(self) -> None:
        model = _chain([{"id": "gain-node"}, {"id": "filter-node"}])
        result = inject_component_defaults(model, registry=_registry())
        gain_params = result.chains[0].nodes[0].parameters
        filter_params = result.chains[0].nodes[1].parameters
        assert gain_params == {"gain-db": 0.0, "sample-rate": 48000.0}
        assert filter_params == {"order": 4}

    def test_all_defaults_already_set_returns_same_model(self) -> None:
        model = _chain([{"id": "gain-node", "parameters": {"gain-db": 1.0, "sample-rate": 8000.0}}])
        result = inject_component_defaults(model, registry=_registry())
        assert result is model
