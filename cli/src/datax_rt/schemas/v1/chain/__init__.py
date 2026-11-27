# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Signal chain schema models — v1."""

from __future__ import annotations

import copy
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from datax_rt.component.registry import ComponentRegistry

from .chain import *
from .iio import *
from .model import *
from .node import *
from .settings import *
from .targets import *


def json_schema() -> dict:
    """Return the JSON Schema for a signal chain descriptor."""
    return SignalChainModel.model_json_schema()


def enriched_json_schema(registry: ComponentRegistry) -> dict:
    """Return the signal chain JSON Schema enriched with component-aware node hints.

    Modifies ``NodeModel`` in-place within the generated schema:

    * ``id`` gains an ``enum`` of all registered component IDs (completion list).
    * An ``allOf`` block of ``if/then`` entries is appended — one per component.
      Each entry activates only when ``id`` matches the component's const, so
      editors narrow ``parameters`` completions to that component's declared params
      without contaminating other nodes.

    When *registry* is empty the plain :func:`json_schema` result is returned.
    """
    from datax_rt.component.validation import component_validator

    schema = copy.deepcopy(SignalChainModel.model_json_schema())

    if not registry:
        return schema

    node = schema["$defs"]["NodeModel"]
    id_field = node["properties"]["id"]

    # Constrain id to known component IDs for completion.
    node["properties"]["id"] = {k: v for k, v in id_field.items() if k in ("description", "title")}
    node["properties"]["id"]["enum"] = sorted(registry.components)

    # Build one if/then per component for parameter-level completions.
    if_then_blocks = []
    for registered_name, component in registry.items():
        validator = component_validator(component)
        params_schema = validator.model_json_schema(by_alias=True)
        params_props = params_schema.get("properties") or {}
        if not params_props:
            continue

        params_obj: dict = {
            "type": "object",
            "properties": params_props,
            "additionalProperties": True,
        }
        if "required" in params_schema:
            params_obj["required"] = params_schema["required"]

        if_then_blocks.append(
            {
                "if": {"properties": {"id": {"const": registered_name}}, "required": ["id"]},
                "then": {
                    "properties": {
                        "parameters": {
                            "anyOf": [params_obj, {"type": "null"}],
                            "default": None,
                            "title": "Parameters",
                        }
                    }
                },
            }
        )

    if if_then_blocks:
        node["allOf"] = if_then_blocks

    return schema
