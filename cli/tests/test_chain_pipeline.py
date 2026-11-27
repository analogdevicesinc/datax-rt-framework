# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for chain validation pipeline."""

from __future__ import annotations

import logging
from pathlib import Path

import pytest
import yaml

from datax_rt.chain import (
    ChainValidationError,
    load_signal_chain,
    run_pipeline,
)
from datax_rt.chain.passes import (
    check_dataflow,
    check_topology,
    inject_chain_parameters,
    resolve_node_id,
    validate_parameters,
)
from datax_rt.component import ComponentRegistry
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel

_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def _source() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "adc-source",
            "dataflow": {"output": ["float"]},
            "build": _BUILD_MIN,
        }
    )


def _process() -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": "gain-node",
            "dataflow": {"input": ["float"], "output": ["float"]},
            "parameters": {
                "definitions": [
                    {"id": "gain-db", "type": "float", "required": True},
                    {"id": "sample-rate", "type": "float"},
                ]
            },
            "build": _BUILD_MIN,
        }
    )


def _sink() -> ComponentModel:
    return ComponentModel.model_validate(
        {"version": "1.0", "id": "dac-sink", "dataflow": {"input": ["float"]}, "build": _BUILD_MIN}
    )


def _registry() -> ComponentRegistry:
    reg = ComponentRegistry()
    reg.register(_source())
    reg.register(_process())
    reg.register(_sink())
    return reg


def _signal_chain(nodes: list[dict], chain_params: dict | None = None) -> SignalChainModel:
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


class TestInjectChainParameters:
    def test_chain_params_merged_into_node(self) -> None:
        model = _signal_chain(
            [{"id": "gain-node"}],
            chain_params={"gain-db": 6.0},
        )
        result = inject_chain_parameters(model, registry=_registry())
        assert result.chains[0].nodes[0].parameters == {"gain-db": 6.0}

    def test_node_params_win_over_chain(self) -> None:
        model = _signal_chain(
            [{"id": "gain-node", "parameters": {"gain-db": 12.0}}],
            chain_params={"gain-db": 6.0, "sample-rate": 48000.0},
        )
        result = inject_chain_parameters(model, registry=_registry())
        params = result.chains[0].nodes[0].parameters
        assert params["gain-db"] == 12.0
        assert params["sample-rate"] == 48000.0

    def test_no_chain_params_returns_model_unchanged(self) -> None:
        model = _signal_chain([{"id": "adc-source"}])
        result = inject_chain_parameters(model, registry=_registry())
        assert result is model

    def test_multiple_nodes_all_receive_chain_params(self) -> None:
        model = _signal_chain(
            [{"id": "adc-source"}, {"id": "gain-node"}],
            chain_params={"gain-db": 3.0},
        )
        result = inject_chain_parameters(model, registry=_registry())
        source_node = next(n for n in result.chains[0].nodes if n.id == "adc-source")
        gain_node = next(n for n in result.chains[0].nodes if n.id == "gain-node")
        assert source_node.parameters is None
        assert gain_node.parameters == {"gain-db": 3.0}


class TestResolveNodeTypes:
    def test_all_found(self) -> None:
        model = _signal_chain([{"id": "adc-source"}, {"id": "gain-node"}, {"id": "dac-sink"}])
        resolve_node_id(model, registry=_registry())

    def test_unknown_raises(self) -> None:
        model = _signal_chain([{"id": "nonexistent"}])
        with pytest.raises(ChainValidationError, match="Unknown component type"):
            resolve_node_id(model, registry=_registry())


class TestValidateParameters:
    def test_valid_params(self) -> None:
        model = _signal_chain([{"id": "gain-node", "parameters": {"gain-db": 6.0}}])
        reg = _registry()
        resolve_node_id(model, registry=reg)
        validate_parameters(model, registry=reg)

    def test_missing_required_raises(self) -> None:
        model = _signal_chain([{"id": "gain-node"}])
        reg = _registry()
        resolve_node_id(model, registry=reg)
        with pytest.raises(ChainValidationError):
            validate_parameters(model, registry=reg)

    def test_chain_params_injected_then_validated(self) -> None:
        model = _signal_chain(
            [{"id": "gain-node"}],
            chain_params={"gain-db": 6.0},
        )
        model = inject_chain_parameters(model, registry=_registry())
        validate_parameters(model, registry=_registry())


class TestCheckTopology:
    def test_correct_order(self) -> None:
        model = _signal_chain(
            [
                {"id": "adc-source"},
                {"id": "gain-node", "parameters": {"gain-db": 1.0}},
                {"id": "dac-sink"},
            ]
        )
        check_topology(model, registry=_registry())

    def test_misplaced_source_warns(self, caplog: pytest.LogCaptureFixture) -> None:
        caplog.set_level(logging.WARNING, logger="datax_rt.chain.passes")
        model = _signal_chain(
            [{"id": "gain-node", "parameters": {"gain-db": 1.0}}, {"id": "adc-source"}]
        )
        check_topology(model, registry=_registry())
        assert "Source node appears after" in caplog.text


class TestCheckDataflow:
    def test_compatible_chain(self) -> None:
        model = _signal_chain(
            [
                {"id": "adc-source"},
                {"id": "gain-node", "parameters": {"gain-db": 1.0}},
                {"id": "dac-sink"},
            ]
        )
        check_dataflow(model, registry=_registry())

    def test_mismatch_warns(self, caplog: pytest.LogCaptureFixture) -> None:
        caplog.set_level(logging.WARNING, logger="datax_rt.chain.passes")
        int_source = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "int-source",
                "dataflow": {"output": ["int16_t"]},
                "build": _BUILD_MIN,
            }
        )
        reg = _registry()
        reg.register(int_source)
        model = _signal_chain(
            [{"id": "int-source"}, {"id": "gain-node", "parameters": {"gain-db": 1.0}}]
        )
        check_dataflow(model, registry=reg)
        assert "dtype mismatch" in caplog.text


class TestRunPipeline:
    def test_threads_model_through_passes(self) -> None:
        sentinel = object()

        def pass_a(model: SignalChainModel, /, **_: object) -> SignalChainModel:
            model.__dict__["_marker"] = sentinel  # type: ignore[attr-defined]
            return model

        def pass_b(model: SignalChainModel, /, **_: object) -> SignalChainModel:
            assert model.__dict__.get("_marker") is sentinel
            return model

        model = _signal_chain([{"id": "adc-source"}])
        run_pipeline(model, {"registry": _registry()}, [pass_a, pass_b])

    def test_stops_on_first_raise(self) -> None:
        called: list[str] = []

        def pass_a(model: SignalChainModel, /, **_: object) -> SignalChainModel:  # noqa: ARG001
            called.append("a")
            raise ChainValidationError(["fail"])

        def pass_b(model: SignalChainModel, /, **_: object) -> SignalChainModel:
            called.append("b")
            return model

        model = _signal_chain([{"id": "adc-source"}])
        with pytest.raises(ChainValidationError):
            run_pipeline(model, {"registry": _registry()}, [pass_a, pass_b])
        assert called == ["a"]


class TestLoadSignalChain:
    def test_returns_model(self, tmp_path: Path) -> None:
        chain_yaml = {
            "version": "1.0",
            "name": "test-app",
            "platform": "zephyr",
            "targets": [{"id": "dsp", "role": "parent", "target": "board/soc/sub"}],
            "chains": [
                {
                    "id": "main",
                    "target": "dsp",
                    "nodes": [
                        {"id": "adc-source"},
                        {"id": "gain-node", "parameters": {"gain-db": 1.0}},
                        {"id": "dac-sink"},
                    ],
                }
            ],
        }
        path = tmp_path / "signal_chain.yaml"
        path.write_text(yaml.dump(chain_yaml))

        model = load_signal_chain(path, _registry())
        assert model.name == "test-app"
        assert len(model.chains[0].nodes) == 3

    def test_chain_params_injected_into_nodes(self, tmp_path: Path) -> None:
        chain_yaml = {
            "version": "1.0",
            "name": "test-app",
            "platform": "zephyr",
            "targets": [{"id": "dsp", "role": "parent", "target": "board/soc/sub"}],
            "chains": [
                {
                    "id": "main",
                    "target": "dsp",
                    "parameters": {"gain-db": 6.0},
                    "nodes": [
                        {"id": "gain-node"},
                    ],
                }
            ],
        }
        path = tmp_path / "signal_chain.yaml"
        path.write_text(yaml.dump(chain_yaml))

        model = load_signal_chain(path, _registry())
        assert model.chains[0].nodes[0].parameters == {"gain-db": 6.0}

    def test_schema_error_raises_validation_error(self, tmp_path: Path) -> None:
        from pydantic import ValidationError

        path = tmp_path / "signal_chain.yaml"
        path.write_text("version: '1.0'\nname: broken\n")

        with pytest.raises(ValidationError):
            load_signal_chain(path, _registry())

    def test_external_paths_resolved_in_pipeline(self, tmp_path: Path) -> None:
        chain_yaml = {
            "version": "1.0",
            "name": "ext-app",
            "platform": "posix",
            "targets": [{"id": "host", "role": "parent", "target": "host"}],
            "chains": [
                {
                    "id": "main",
                    "target": "host",
                    "nodes": [
                        {
                            "id": "external",
                            "target": "host",
                            "parameters": {
                                "sources": ["algo/gain.c"],
                                "headers": ["algo/gain.h"],
                            },
                        }
                    ],
                }
            ],
        }

        path = tmp_path / "signal_chain.yaml"
        path.write_text(yaml.dump(chain_yaml))

        reg = _registry()
        reg.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": "external",
                    "build": _BUILD_MIN,
                }
            )
        )

        model = load_signal_chain(path, reg)
        params = model.chains[0].nodes[0].parameters
        assert params is not None
        assert params["sources"] == [str((tmp_path / "algo" / "gain.c").resolve())]
        assert params["headers"] == [str((tmp_path / "algo" / "gain.h").resolve())]
