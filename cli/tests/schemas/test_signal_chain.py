# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for signal chain schema: SignalChainModel, ChainModel, NodeModel, TargetModel."""

from __future__ import annotations

from pathlib import Path

import pytest
from pydantic import ValidationError

from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.yaml import load_yaml

_FIXTURES = Path(__file__).parents[1] / "fixtures" / "schemas" / "chain"
_INVALID = _FIXTURES / "invalid"


def _load(name: str) -> SignalChainModel:
    return SignalChainModel.model_validate(load_yaml(_FIXTURES / name))


def _load_invalid(name: str) -> object:
    return load_yaml(_INVALID / name)


# ---------------------------------------------------------------------------
# Valid fixtures — parametrized smoke tests
# ---------------------------------------------------------------------------

_VALID_FIXTURES = list(_FIXTURES.glob("*.yaml"))


@pytest.mark.parametrize("yaml_path", _VALID_FIXTURES, ids=lambda p: p.stem)
def test_valid_fixture_parses(yaml_path: Path) -> None:
    m = SignalChainModel.model_validate(load_yaml(yaml_path))
    assert m.name
    assert m.platform
    assert m.targets
    assert m.chains


# ---------------------------------------------------------------------------
# Invalid fixtures — parametrized rejection tests
# ---------------------------------------------------------------------------

_INVALID_FIXTURES = list(_INVALID.glob("*.yaml"))


@pytest.mark.parametrize("yaml_path", _INVALID_FIXTURES, ids=lambda p: p.stem)
def test_invalid_fixture_rejected(yaml_path: Path) -> None:
    with pytest.raises(ValidationError):
        SignalChainModel.model_validate(load_yaml(yaml_path))


# ---------------------------------------------------------------------------
# minimal.yaml — structural assertions
# ---------------------------------------------------------------------------


class TestMinimalFixture:
    def test_version(self) -> None:
        assert _load("minimal.yaml").version == "1.0"

    def test_name(self) -> None:
        assert _load("minimal.yaml").name == "minimal-app"

    def test_platform(self) -> None:
        assert _load("minimal.yaml").platform == "zephyr"

    def test_description_absent(self) -> None:
        assert _load("minimal.yaml").description is None

    def test_single_parent_target(self) -> None:
        m = _load("minimal.yaml")
        assert len(m.targets) == 1
        assert m.targets[0].id == "dsp"
        assert m.targets[0].role == "parent"
        assert m.targets[0].target == "test_board/test_soc/dsp"

    def test_single_chain(self) -> None:
        m = _load("minimal.yaml")
        assert len(m.chains) == 1
        assert m.chains[0].id == "main"

    def test_single_node(self) -> None:
        node = _load("minimal.yaml").chains[0].nodes[0]
        assert node.id == "gain"
        assert node.target is None
        assert node.parameters is None


# ---------------------------------------------------------------------------
# full.yaml — all features
# ---------------------------------------------------------------------------


class TestFullFixture:
    def test_description(self) -> None:
        assert _load("full.yaml").description == "Simple DSP signal chain."

    def test_two_targets(self) -> None:
        m = _load("full.yaml")
        assert len(m.targets) == 2
        roles = {t.id: t.role for t in m.targets}
        assert roles["dsp"] == "parent"
        assert roles["mcu"] == "child"

    def test_chain_target_and_parameters(self) -> None:
        chain = _load("full.yaml").chains[0]
        assert chain.target == "dsp"
        assert chain.parameters is not None
        assert chain.parameters["sample-rate"] == 48000.0

    def test_node_count(self) -> None:
        assert len(_load("full.yaml").chains[0].nodes) == 3

    def test_node_parameters(self) -> None:
        nodes = _load("full.yaml").chains[0].nodes
        assert nodes[0].parameters == {"channels": 2}
        assert nodes[1].parameters == {"gain-db": 6.0}

    def test_node_target_override(self) -> None:
        last_node = _load("full.yaml").chains[0].nodes[-1]
        assert last_node.target == "mcu"


# ---------------------------------------------------------------------------
# multi-chain.yaml — multiple chains and template node type
# ---------------------------------------------------------------------------


class TestMultiChainFixture:
    def test_two_chains(self) -> None:
        m = _load("multi-chain.yaml")
        assert len(m.chains) == 2
        assert m.chains[0].id == "rx-chain"
        assert m.chains[1].id == "tx-chain"

    def test_template_node_type(self) -> None:
        nodes = _load("multi-chain.yaml").chains[1].nodes
        sine = next(n for n in nodes if n.id == "sine")
        assert sine.id == "sine"

    def test_per_chain_targets(self) -> None:
        m = _load("multi-chain.yaml")
        assert m.chains[0].target == "core0"
        assert m.chains[1].target == "core1"
