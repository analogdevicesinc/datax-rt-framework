# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for link profile selection."""

from __future__ import annotations

import pytest

from datax_rt.codegen.link_resolution import _check_link_pairs, _select_profiles
from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain.app_link import AppLinkModel
from datax_rt.schemas.v1.component.model import ComponentModel
from datax_rt.schemas.v1.target.soc import LinkProfile

_SAME_SOC_A = "board/soc1/mcu"
_SAME_SOC_B = "board/soc1/dsp"
_OTHER_SOC = "board/soc2/mcu"


def _link(link_id: str, reach: str) -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": link_id,
            "type": "link",
            "link": {"reach": reach, "ports": []},
            "build": {"class-name": f"{link_id.capitalize()}Link", "header": f"{link_id}.hpp"},
        }
    )


@pytest.fixture()
def registry() -> ComponentRegistry:
    reg = ComponentRegistry()
    reg.register(_link("shm", "on-chip"))
    reg.register(_link("stream", "off-chip"))
    return reg


_SHM = LinkProfile(id="shm", link="shm")
_UART = LinkProfile(id="uart", link="stream")


def _select(
    registry: ComponentRegistry,
    target_b: str,
    use: str | None = None,
) -> tuple[LinkProfile, LinkProfile]:
    app_link = AppLinkModel(between=("a", "b"), use=use) if use else None
    return _select_profiles(
        "a", "b", [_SHM, _UART], [_SHM, _UART], _SAME_SOC_A, target_b, app_link, registry
    )


class TestOnChipLinks:
    def test_auto_selection_offers_on_chip_profile_on_same_soc(
        self, registry: ComponentRegistry
    ) -> None:
        with pytest.raises(ValueError, match=r"ambiguous link profiles \['shm', 'uart'\]"):
            _select(registry, _SAME_SOC_B)

    def test_auto_selection_drops_on_chip_profile_across_socs(
        self, registry: ComponentRegistry
    ) -> None:
        profile_a, _ = _select(registry, _OTHER_SOC)
        assert profile_a.id == "uart"

    def test_use_on_chip_profile_on_same_soc_is_accepted(self, registry: ComponentRegistry) -> None:
        profile_a, _ = _select(registry, _SAME_SOC_B, use="shm")
        assert profile_a.id == "shm"

    def test_use_off_chip_profile_across_socs_is_accepted(
        self, registry: ComponentRegistry
    ) -> None:
        profile_a, _ = _select(registry, _OTHER_SOC, use="uart")
        assert profile_a.id == "uart"

    def test_use_on_chip_profile_across_socs_raises(self, registry: ComponentRegistry) -> None:
        with pytest.raises(ValueError, match=r"link 'shm' .* is on-chip, but .* different SoCs"):
            _select(registry, _OTHER_SOC, use="shm")


class TestLinkPairs:
    def test_distinct_pairs_are_accepted(self) -> None:
        _check_link_pairs([("a", "b"), ("a", "c")])

    def test_self_link_raises(self) -> None:
        with pytest.raises(ValueError, match="'a' and itself"):
            _check_link_pairs([("a", "a")])

    @pytest.mark.parametrize("second", [("a", "b"), ("b", "a")])
    def test_repeated_pair_raises(self, second: tuple[str, str]) -> None:
        with pytest.raises(ValueError, match="linked more than once"):
            _check_link_pairs([("a", "b"), second])
