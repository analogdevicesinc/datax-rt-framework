# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for resolve_external_paths pass."""

from __future__ import annotations

from pathlib import Path

from datax_rt.chain.passes import resolve_external_paths
from datax_rt.schemas.v1.chain import SignalChainModel

_EXTERNAL_PARAMS = {
    "include": "gain_param/gain_param.h",
    "sources": ["gain_param/gain_param.c"],
    "headers": ["gain_param/gain_param.h"],
    "step": "gain_param_step",
    "initialize": "gain_param_initialize",
    "terminate": "gain_param_terminate",
    "input-symbol": "gain_param_In1",
    "output-symbol": "gain_param_Out1",
    "algo-params": ["gain_val1"],
    "gain_val1": 10.0,
}


def _model(params: dict | None = None) -> SignalChainModel:
    return SignalChainModel.model_validate(
        {
            "version": "1.0",
            "name": "extdemo",
            "platform": "posix",
            "targets": [{"id": "host", "role": "parent", "target": "native_sim"}],
            "chains": [
                {
                    "id": "main",
                    "target": "host",
                    "nodes": [
                        {
                            "id": "external",
                            "target": "host",
                            "parameters": params or dict(_EXTERNAL_PARAMS),
                        }
                    ],
                }
            ],
        }
    )


def test_relative_entries_resolve_against_yaml_dir(tmp_path: Path) -> None:
    chain_dir = tmp_path / "chain"
    chain_dir.mkdir(parents=True)

    model = _model()
    result = resolve_external_paths(model, yaml_dir=chain_dir)

    params = result.chains[0].nodes[0].parameters
    assert params is not None
    assert params["sources"] == [str((chain_dir / "gain_param" / "gain_param.c").resolve())]
    assert params["headers"] == [str((chain_dir / "gain_param" / "gain_param.h").resolve())]


def test_absolute_entries_are_normalized(tmp_path: Path) -> None:
    algo_dir = tmp_path / "somewhere" / "algo"
    source_path = algo_dir / ".." / "algo" / "gain_param.c"
    header_path = algo_dir / ".." / "algo" / "gain_param.h"

    params = dict(_EXTERNAL_PARAMS)
    params["sources"] = [str(source_path)]
    params["headers"] = [str(header_path)]

    model = _model(params)
    result = resolve_external_paths(model, yaml_dir=tmp_path / "chain")

    node_params = result.chains[0].nodes[0].parameters
    assert node_params is not None
    assert node_params["sources"] == [str((algo_dir / "gain_param.c").resolve())]
    assert node_params["headers"] == [str((algo_dir / "gain_param.h").resolve())]


def test_relative_entries_preserved_without_yaml_dir() -> None:
    model = _model()
    result = resolve_external_paths(model)

    params = result.chains[0].nodes[0].parameters
    assert params is not None
    assert params["sources"] == ["gain_param/gain_param.c"]
    assert params["headers"] == ["gain_param/gain_param.h"]
