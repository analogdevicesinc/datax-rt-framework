# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for backend.filters — naming utilities and chain collection filters."""

from __future__ import annotations

import pytest

from datax_rt.codegen.filters import (
    all_nodes,
    chains_for,
    nodes_for,
    pascal_case,
    snake_case,
)

# Minimal enriched chain fixture — mirrors post-_enrich_nodes state.
_CHAINS = [
    {
        "id": "main",
        "target": "mcu",
        "nodes": [
            {"id": "source", "target": "mcu", "cmake_name": "source", "enum_name": "NodeSource"},
            {"id": "gain", "target": "dsp", "cmake_name": "gain", "enum_name": "NodeGain"},
            {"id": "fft", "target": "dsp", "cmake_name": "fft", "enum_name": "NodeFft"},
            {"id": "sink", "target": "mcu", "cmake_name": "sink", "enum_name": "NodeSink"},
        ],
    }
]


class TestPascalCase:
    @pytest.mark.parametrize(
        ("input_", "expected"),
        [
            ("mcu", "Mcu"),
            ("dsp", "Dsp"),
            ("iio-source", "IioSource"),
            ("gain1", "Gain1"),
            ("my_node", "MyNode"),
        ],
    )
    def test_conversion(self, input_: str, expected: str) -> None:
        assert pascal_case(input_) == expected


class TestSnakeCase:
    @pytest.mark.parametrize(
        ("input_", "expected"),
        [
            ("GainNode", "gain_node"),
            ("BPFNode", "bpf_node"),
            ("NDSPBiquadNode", "ndsp_biquad_node"),
            ("SineWave2Node", "sine_wave2_node"),
            ("IIOSourceNode", "iio_source_node"),
            ("simple", "simple"),
        ],
    )
    def test_conversion(self, input_: str, expected: str) -> None:
        assert snake_case(input_) == expected


class TestNodesFor:
    def test_returns_nodes_for_target(self) -> None:
        result = nodes_for(_CHAINS, "mcu")
        assert [n["id"] for n in result] == ["source", "sink"]

    def test_excludes_other_target(self) -> None:
        result = nodes_for(_CHAINS, "dsp")
        assert [n["id"] for n in result] == ["gain", "fft"]

    def test_deduplicates_across_chains(self) -> None:
        chains = [
            {"id": "c1", "nodes": [{"id": "a", "target": "mcu"}]},
            {"id": "c2", "nodes": [{"id": "a", "target": "mcu"}, {"id": "b", "target": "mcu"}]},
        ]
        result = nodes_for(chains, "mcu")
        assert [n["id"] for n in result] == ["a", "b"]

    def test_preserves_first_appearance_order(self) -> None:
        result = nodes_for(_CHAINS, "mcu")
        assert result[0]["id"] == "source"
        assert result[1]["id"] == "sink"

    def test_same_objects_not_copies(self) -> None:
        result = nodes_for(_CHAINS, "mcu")
        assert result[0] is _CHAINS[0]["nodes"][0]

    def test_empty_when_no_match(self) -> None:
        assert nodes_for(_CHAINS, "unknown") == []


class TestAllNodes:
    def test_returns_all_unique_nodes(self) -> None:
        result = all_nodes(_CHAINS)
        assert [n["id"] for n in result] == ["source", "gain", "fft", "sink"]

    def test_deduplicates_across_chains(self) -> None:
        chains = [
            {"id": "c1", "nodes": [{"id": "a", "target": "mcu"}]},
            {"id": "c2", "nodes": [{"id": "a", "target": "mcu"}, {"id": "b", "target": "dsp"}]},
        ]
        result = all_nodes(chains)
        assert [n["id"] for n in result] == ["a", "b"]

    def test_preserves_first_appearance_order(self) -> None:
        result = all_nodes(_CHAINS)
        assert result[0]["id"] == "source"
        assert result[1]["id"] == "gain"

    def test_same_objects_not_copies(self) -> None:
        result = all_nodes(_CHAINS)
        assert result[0] is _CHAINS[0]["nodes"][0]


class TestChainsFor:
    def test_returns_chains_with_target_nodes(self) -> None:
        result = chains_for(_CHAINS, "mcu")
        assert len(result) == 1
        assert result[0]["id"] == "main"
        assert [n["id"] for n in result[0]["nodes"]] == ["source", "sink"]

    def test_excludes_nodes_for_other_target(self) -> None:
        result = chains_for(_CHAINS, "dsp")
        assert [n["id"] for n in result[0]["nodes"]] == ["gain", "fft"]

    def test_omits_chains_with_no_nodes_for_target(self) -> None:
        chains = [
            {"id": "c1", "nodes": [{"id": "a", "target": "mcu"}]},
            {"id": "c2", "nodes": [{"id": "b", "target": "dsp"}]},
        ]
        result = chains_for(chains, "mcu")
        assert len(result) == 1
        assert result[0]["id"] == "c1"

    def test_same_node_objects_not_copies(self) -> None:
        result = chains_for(_CHAINS, "mcu")
        assert result[0]["nodes"][0] is _CHAINS[0]["nodes"][0]
