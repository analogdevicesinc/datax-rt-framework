# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for enriched_json_schema — component-aware signal chain schema generation."""

from __future__ import annotations

from typing import Any

import pytest

from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain import enriched_json_schema, json_schema
from datax_rt.schemas.v1.component.model import ComponentModel

# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------


_BUILD_MIN = {"class-name": "TestNode", "header": "test_node.hpp"}


def _make_component(params: list[dict[str, Any]], component_id: str) -> ComponentModel:
    return ComponentModel.model_validate(
        {
            "version": "1.0",
            "id": component_id,
            "parameters": {"definitions": params},
            "build": _BUILD_MIN,
        }
    )


def _make_component_no_params(component_id: str) -> ComponentModel:
    return ComponentModel.model_validate(
        {"version": "1.0", "id": component_id, "build": _BUILD_MIN}
    )


def _make_registry(*components: ComponentModel) -> ComponentRegistry:
    reg = ComponentRegistry()
    for c in components:
        reg.register(c)
    return reg


def _node_model(schema: dict) -> dict:
    return schema["$defs"]["NodeModel"]


# ---------------------------------------------------------------------------
# Empty registry — falls back to plain schema
# ---------------------------------------------------------------------------


class TestEmptyRegistry:
    def test_empty_registry_returns_plain_schema(self) -> None:
        reg = ComponentRegistry()
        enriched = enriched_json_schema(reg)
        plain = json_schema()
        assert enriched == plain

    def test_empty_registry_no_allof_on_node_model(self) -> None:
        reg = ComponentRegistry()
        enriched = enriched_json_schema(reg)
        assert "allOf" not in _node_model(enriched)


# ---------------------------------------------------------------------------
# ID enum
# ---------------------------------------------------------------------------


class TestIdEnum:
    def test_id_becomes_enum(self) -> None:
        reg = _make_registry(
            _make_component_no_params("gain-node"),
            _make_component_no_params("sine-wave"),
        )
        node = _node_model(enriched_json_schema(reg))
        assert node["properties"]["id"]["enum"] == ["gain-node", "sine-wave"]

    def test_id_enum_is_sorted(self) -> None:
        reg = _make_registry(
            _make_component_no_params("z-node"),
            _make_component_no_params("a-node"),
        )
        node = _node_model(enriched_json_schema(reg))
        assert node["properties"]["id"]["enum"] == ["a-node", "z-node"]

    def test_id_description_preserved(self) -> None:
        reg = _make_registry(_make_component_no_params("gain-node"))
        node = _node_model(enriched_json_schema(reg))
        assert "description" in node["properties"]["id"]


# ---------------------------------------------------------------------------
# No-param component — no if/then entry added
# ---------------------------------------------------------------------------


class TestNoParamComponent:
    def test_no_params_produces_no_allof(self) -> None:
        reg = _make_registry(_make_component_no_params("passthrough"))
        node = _node_model(enriched_json_schema(reg))
        assert "allOf" not in node

    def test_no_params_id_enum_still_present(self) -> None:
        reg = _make_registry(_make_component_no_params("passthrough"))
        node = _node_model(enriched_json_schema(reg))
        assert node["properties"]["id"]["enum"] == ["passthrough"]


# ---------------------------------------------------------------------------
# Component with parameters — if/then blocks
# ---------------------------------------------------------------------------


class TestParameterSchema:
    def _gain_node(self) -> ComponentModel:
        return _make_component(
            [
                {"id": "gain-db", "type": "float", "default": 0.0},
                {"id": "channels", "type": "int", "required": True},
            ],
            "gain-node",
        )

    def test_allof_block_present(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        assert "allOf" in node

    def test_if_matches_component_id(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        block = node["allOf"][0]
        assert block["if"]["properties"]["id"]["const"] == "gain-node"

    def test_then_contains_parameters(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        block = node["allOf"][0]
        assert "parameters" in block["then"]["properties"]

    def test_parameter_properties_present(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        params = node["allOf"][0]["then"]["properties"]["parameters"]
        props = params["anyOf"][0]["properties"]
        assert "gain-db" in props
        assert "channels" in props

    def test_required_param_in_required_list(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        params_obj = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]
        assert "channels" in params_obj["required"]

    def test_optional_param_not_in_required_list(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        params_obj = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]
        assert "gain-db" not in params_obj.get("required", [])

    def test_parameters_allows_null(self) -> None:
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        params = node["allOf"][0]["then"]["properties"]["parameters"]
        any_of_types = [s.get("type") for s in params["anyOf"]]
        assert "null" in any_of_types

    def test_additional_properties_allowed_on_params_object(self) -> None:
        # Extra params are permitted: the runtime only warns on undeclared params,
        # and some components (e.g. the external-algorithm wrapper) take dynamic
        # parameters. The schema must not flag those as errors in the editor.
        node = _node_model(enriched_json_schema(_make_registry(self._gain_node())))
        params_obj = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]
        assert params_obj["additionalProperties"] is True


# ---------------------------------------------------------------------------
# Validation rules embedded in parameter schemas
# ---------------------------------------------------------------------------


class TestValidationRules:
    def test_bounds_emitted(self) -> None:
        comp = _make_component(
            [{"id": "vol", "type": "float", "validation": {"bounds": [0.0, 1.0]}}],
            "vol-node",
        )
        node = _node_model(enriched_json_schema(_make_registry(comp)))
        prop = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]["properties"]["vol"]
        assert prop["minimum"] == 0.0
        assert prop["maximum"] == 1.0

    def test_one_of_emitted_as_enum(self) -> None:
        comp = _make_component(
            [{"id": "rate", "type": "int", "validation": {"one-of": [8000, 16000, 48000]}}],
            "rate-node",
        )
        node = _node_model(enriched_json_schema(_make_registry(comp)))
        prop = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]["properties"][
            "rate"
        ]
        assert prop["enum"] == [8000, 16000, 48000]

    def test_string_enum_emitted(self) -> None:
        comp = _make_component(
            [{"id": "mode", "type": "string", "enum": ["mono", "stereo"]}],
            "audio-node",
        )
        node = _node_model(enriched_json_schema(_make_registry(comp)))
        prop = node["allOf"][0]["then"]["properties"]["parameters"]["anyOf"][0]["properties"][
            "mode"
        ]
        assert prop["enum"] == ["mono", "stereo"]


# ---------------------------------------------------------------------------
# Two components — no cross-contamination
# ---------------------------------------------------------------------------


class TestTwoComponents:
    def test_two_if_then_blocks(self) -> None:
        reg = _make_registry(
            _make_component([{"id": "gain-db", "type": "float"}], "gain-node"),
            _make_component([{"id": "delayless", "type": "bool"}], "gain-ndsp-node"),
        )
        node = _node_model(enriched_json_schema(reg))
        assert len(node["allOf"]) == 2

    def test_gain_node_has_no_delayless(self) -> None:
        reg = _make_registry(
            _make_component([{"id": "gain-db", "type": "float"}], "gain-node"),
            _make_component([{"id": "delayless", "type": "bool"}], "gain-ndsp-node"),
        )
        node = _node_model(enriched_json_schema(reg))
        gain_block = next(
            b for b in node["allOf"] if b["if"]["properties"]["id"]["const"] == "gain-node"
        )
        props = gain_block["then"]["properties"]["parameters"]["anyOf"][0]["properties"]
        assert "delayless" not in props
        assert "gain-db" in props

    def test_ndsp_node_has_delayless(self) -> None:
        reg = _make_registry(
            _make_component([{"id": "gain-db", "type": "float"}], "gain-node"),
            _make_component([{"id": "delayless", "type": "bool"}], "gain-ndsp-node"),
        )
        node = _node_model(enriched_json_schema(reg))
        ndsp_block = next(
            b for b in node["allOf"] if b["if"]["properties"]["id"]["const"] == "gain-ndsp-node"
        )
        props = ndsp_block["then"]["properties"]["parameters"]["anyOf"][0]["properties"]
        assert "delayless" in props
        assert "gain-db" not in props

    def test_no_extra_defs_added(self) -> None:
        reg = _make_registry(
            _make_component([{"id": "x", "type": "float"}], "node-a"),
            _make_component([{"id": "y", "type": "float"}], "node-b"),
        )
        schema = enriched_json_schema(reg)
        extra_keys = [k for k in schema["$defs"] if k.startswith("Node_")]
        assert extra_keys == []


# ---------------------------------------------------------------------------
# Aliased components — conditionals must use the registered alias id
# ---------------------------------------------------------------------------


class TestAliasedComponents:
    def test_alias_id_activates_parameter_schema(self) -> None:
        component = ComponentModel.model_validate(
            {
                "version": "1.0",
                "id": "sinewave",
                "template": {"arguments": ["T"], "aliases": {"sinewave-float": {"T": "float"}}},
                "parameters": {
                    "definitions": [
                        {"id": "frequency", "type": "float", "default": 1.0},
                    ]
                },
                "build": _BUILD_MIN,
            }
        )
        reg = ComponentRegistry()
        reg.register(component)

        node = _node_model(enriched_json_schema(reg))
        assert node["properties"]["id"]["enum"] == ["sinewave-float"]

        block = node["allOf"][0]
        assert block["if"]["properties"]["id"]["const"] == "sinewave-float"

        params = block["then"]["properties"]["parameters"]["anyOf"][0]["properties"]
        assert "frequency" in params
