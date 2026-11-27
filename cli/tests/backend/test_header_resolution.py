# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for per-platform include header resolution."""

from __future__ import annotations

import pytest

from datax_rt.codegen.utils import _enrich_nodes, _resolve_header
from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.component.model import ComponentModel

_PER_PLATFORM = {
    "zephyr": "modules/zephyr/node.hpp",
    "bm": "modules/bm/node.hpp",
    "noos": "modules/bm/node.hpp",
}


class TestResolveHeader:
    @pytest.mark.parametrize("platform", ["zephyr", "noos", None])
    def test_string_applies_to_every_platform(self, platform: str | None) -> None:
        assert _resolve_header("modules/gain_node.hpp", platform) == "modules/gain_node.hpp"

    def test_none_stays_none(self) -> None:
        assert _resolve_header(None, "zephyr") is None

    @pytest.mark.parametrize(
        ("platform", "expected"),
        [
            ("zephyr", "modules/zephyr/node.hpp"),
            ("bm", "modules/bm/node.hpp"),
            ("noos", "modules/bm/node.hpp"),
        ],
    )
    def test_mapping_selects_platform_entry(self, platform: str, expected: str) -> None:
        assert _resolve_header(_PER_PLATFORM, platform) == expected

    def test_mapping_without_entry_for_platform_raises(self) -> None:
        with pytest.raises(ValueError, match=r"component 'adc' has no header for platform 'posix'"):
            _resolve_header(_PER_PLATFORM, "posix", "adc")

    def test_mapping_without_platform_is_none(self) -> None:
        assert _resolve_header(_PER_PLATFORM, None) is None


class TestEnrichNodesHeader:
    @pytest.fixture()
    def registry(self) -> ComponentRegistry:
        reg = ComponentRegistry()
        reg.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": "adc",
                    "build": {"class-name": "AdcNode", "header": _PER_PLATFORM},
                }
            )
        )
        return reg

    @pytest.mark.parametrize(
        ("platform", "expected"),
        [
            ("zephyr", "modules/zephyr/node.hpp"),
            ("noos", "modules/bm/node.hpp"),
            (None, None),
        ],
    )
    def test_include_follows_platform(
        self, registry: ComponentRegistry, platform: str | None, expected: str | None
    ) -> None:
        chains = [{"id": "main", "nodes": [{"id": "adc"}]}]
        _enrich_nodes(chains, registry, platform)
        assert chains[0]["nodes"][0]["include"] == expected

    def test_each_node_uses_its_own_target_platform(self, registry: ComponentRegistry) -> None:
        chains = [
            {
                "id": "main",
                "target": "board",
                "nodes": [{"id": "adc"}, {"id": "adc", "target": "mcu"}],
            }
        ]
        targets = [
            {"id": "board", "platform": None},
            {"id": "mcu", "platform": "noos"},
        ]
        _enrich_nodes(chains, registry, "zephyr", targets)
        nodes = chains[0]["nodes"]
        assert nodes[0]["include"] == "modules/zephyr/node.hpp"
        assert nodes[1]["include"] == "modules/bm/node.hpp"

    def test_node_on_platform_without_entry_raises(self, registry: ComponentRegistry) -> None:
        chains = [{"id": "main", "target": "host", "nodes": [{"id": "adc"}]}]
        targets = [{"id": "host", "platform": "posix"}]
        with pytest.raises(ValueError, match="no header for platform 'posix'"):
            _enrich_nodes(chains, registry, "zephyr", targets)
