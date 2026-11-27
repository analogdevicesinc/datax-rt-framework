# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for backend.context — build_target_context."""

from __future__ import annotations

import pytest

from datax_rt.codegen.utils import _enrich_nodes
from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel

# All nodes carry explicit targets — mirrors the post-pipeline state produced
# by inject_target_defaults (chain.target propagated to every node without one).
_TWO_TARGET_CHAIN = {
    "version": "1.0",
    "name": "demo",
    "platform": "zephyr",
    "targets": [
        {"id": "mcu", "role": "parent", "target": "test_board/test_soc/mcu"},
        {"id": "dsp", "role": "child", "target": "test_board/test_soc/dsp"},
    ],
    "chains": [
        {
            "id": "main",
            "target": "mcu",
            "nodes": [
                {"id": "source", "target": "mcu"},
                {"id": "gain", "target": "dsp"},
                {"id": "fft", "target": "dsp"},
                {"id": "sink", "target": "mcu"},
            ],
        }
    ],
}

_NODE_IDS = ["source", "gain", "fft", "sink"]


@pytest.fixture()
def model() -> SignalChainModel:
    return SignalChainModel.model_validate(_TWO_TARGET_CHAIN)


@pytest.fixture()
def registry() -> ComponentRegistry:
    reg = ComponentRegistry()
    for node_id in _NODE_IDS:
        reg.register(
            ComponentModel.model_validate(
                {
                    "version": "1.0",
                    "id": node_id,
                    "build": {
                        "class-name": f"{node_id.capitalize()}Node",
                        "header": f"{node_id}_node.hpp",
                    },
                }
            )
        )
    return reg


def _ctx(
    model: SignalChainModel,
    target_id: str,
    registry: ComponentRegistry,
    **kwargs: object,
) -> dict:
    """Build context inline — mirrors render_target logic."""
    ctx = model.model_dump()
    _enrich_nodes(ctx["chains"], registry)
    ctx["view"] = next(t for t in ctx["targets"] if t["id"] == target_id)
    ctx.update({"source_yaml": f"{model.name}.yaml", "namespace": "example::runtime", **kwargs})
    return ctx


class TestBuildTargetContext:
    def test_schema_keys_preserved(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert ctx["name"] == "demo"
        assert ctx["platform"] == "zephyr"
        assert len(ctx["targets"]) == 2
        assert ctx["targets"][0]["id"] == "mcu"
        assert ctx["targets"][1]["id"] == "dsp"

    def test_view_is_matching_target_dict(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert ctx["view"]["id"] == "mcu"
        assert ctx["view"]["target"] == "test_board/test_soc/mcu"
        assert ctx["view"]["role"] == "parent"

    def test_view_dsp(self, model: SignalChainModel, registry: ComponentRegistry) -> None:
        ctx = _ctx(model, "dsp", registry)
        assert ctx["view"]["id"] == "dsp"
        assert ctx["view"]["target"] == "test_board/test_soc/dsp"
        assert ctx["view"]["role"] == "child"

    def test_no_derived_collection_keys(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert "target_id" not in ctx
        assert "target_ref" not in ctx
        assert "app_name" not in ctx
        assert "log_level" not in ctx
        assert "node_enum" not in ctx
        assert "target_nodes" not in ctx
        assert "target_chains" not in ctx

    def test_chains_nodes_enriched_in_place(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        node = ctx["chains"][0]["nodes"][0]
        assert "enum_name" in node
        assert "enum_index" in node
        assert "component" in node
        assert "include" in node

    def test_chains_nodes_have_no_legacy_flat_fields(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        node = ctx["chains"][0]["nodes"][0]
        assert "class_name" not in node
        assert "cmake_name" not in node
        assert "component_id" not in node

    def test_include_is_basename_of_first_header(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        source = ctx["chains"][0]["nodes"][0]
        assert source["include"] == "source_node.hpp"

    def test_node_component_populated_from_registry(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        source = ctx["chains"][0]["nodes"][0]
        assert source["component"] is not None
        assert source["component"]["id"] == "source"
        assert source["component"]["build"]["class_name"] == "SourceNode"

    def test_node_not_in_registry_has_none_component(self, model: SignalChainModel) -> None:
        empty_registry = ComponentRegistry()
        ctx = model.model_dump()
        _enrich_nodes(ctx["chains"], empty_registry)
        source = ctx["chains"][0]["nodes"][0]
        assert source["component"] is None

    def test_node_enum_name_format(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        source = ctx["chains"][0]["nodes"][0]
        assert source["enum_name"] == "NodeSource"

    def test_node_enum_index_0based_across_all_nodes(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        all_chain_nodes = ctx["chains"][0]["nodes"]
        for i, node in enumerate(all_chain_nodes):
            assert node["enum_index"] == i

    def test_extra_ctx_keys_injected(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = model.model_dump()
        _enrich_nodes(ctx["chains"], registry, ctx.get("platform", ""), ctx.get("targets", []))
        ctx["view"] = next(t for t in ctx["targets"] if t["id"] == "mcu")
        ctx.update({"source_yaml": "demo.yaml", "custom": "val"})
        assert ctx["custom"] == "val"

    def test_extra_ctx_overrides_computed_key(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = model.model_dump()
        _enrich_nodes(ctx["chains"], registry, ctx.get("platform", ""), ctx.get("targets", []))
        ctx["view"] = next(t for t in ctx["targets"] if t["id"] == "mcu")
        ctx.update({"name": "override"})
        assert ctx["name"] == "override"

    def test_source_yaml_present_via_extra_ctx(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert ctx["source_yaml"] == "demo.yaml"

    def test_namespace_present_via_extra_ctx(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert ctx["namespace"] == "example::runtime"

    def test_settings_log_level_accessible_from_schema(self, registry: ComponentRegistry) -> None:
        chain = {**_TWO_TARGET_CHAIN, "settings": {"log-level": "DBG"}}
        model = SignalChainModel.model_validate(chain)
        ctx = _ctx(model, "mcu", registry)
        assert ctx["settings"]["log_level"] == 4

    def test_settings_none_when_not_set(
        self, model: SignalChainModel, registry: ComponentRegistry
    ) -> None:
        ctx = _ctx(model, "mcu", registry)
        assert ctx["settings"] is None
