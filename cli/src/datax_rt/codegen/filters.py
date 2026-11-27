# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Jinja2 filters and naming utilities for C++ / CMake code generation."""

from __future__ import annotations

__all__ = [
    "all_nodes",
    "chains_for",
    "cmake_target_name",
    "cmake_targets_for",
    "external_nodes_for",
    "id_normalize",
    "nodes_for",
    "pascal_case",
    "register_filters",
]

import re
from pathlib import Path
from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    from jinja2 import Environment


def snake_case(name: str) -> str:
    """Convert PascalCase or mixed-case to snake_case.

    >>> snake_case("BiquadNode")
    'biquad_node'
    >>> snake_case("NDSPBiquadNode")
    'ndsp_biquad_node'
    >>> snake_case("BPFNode")
    'bpf_node'
    """
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", s)
    return s.lower()


def id_normalize(component_id: str) -> str:
    """Convert a component ID to a valid C++ UPPER_SNAKE_CASE identifier.

    Component IDs follow the pattern ``^[a-z][a-z0-9-]*$`` — lowercase letters,
    digits, and hyphens. This function replaces hyphens with underscores and
    uppercases the result, producing a token safe for use as a C++ variable name,
    enum value, or macro.

    >>> id_normalize("counter")
    'COUNTER'
    >>> id_normalize("counter-float")
    'COUNTER_FLOAT'
    >>> id_normalize("gain-test")
    'GAIN_TEST'
    >>> id_normalize("iio2-source")
    'IIO2_SOURCE'
    """
    return component_id.replace("-", "_").upper()


def pascal_case(name: str) -> str:
    """Convert kebab-case, snake_case, or plain identifiers to PascalCase.

    >>> pascal_case("mcu")
    'Mcu'
    >>> pascal_case("iio-source")
    'IioSource'
    >>> pascal_case("my_node")
    'MyNode'
    """
    return "".join(word.capitalize() for word in re.split(r"[-_]", name) if word)


def nodes_for(chains: list[dict[str, Any]], target_id: str) -> list[dict[str, Any]]:
    """Return all node instances assigned to target_id, first-appearance order."""
    seen: set[str] = set()
    result: list[dict[str, Any]] = []
    for chain in chains:
        for node in chain["nodes"]:
            enum_name: str = node.get("enum_name", node["id"])
            if node["target"] == target_id and enum_name not in seen:
                seen.add(enum_name)
                result.append(node)
    return result


def chains_for(chains: list[dict[str, Any]], target_id: str) -> list[dict[str, Any]]:
    """Return chains with nodes filtered to target_id; chains with no matching nodes omitted."""
    result: list[dict[str, Any]] = []
    for chain in chains:
        nodes = [n for n in chain["nodes"] if n["target"] == target_id]
        if nodes:
            result.append({"id": chain["id"], "target": chain.get("target"), "nodes": nodes})
    return result


def all_nodes(chains: list[dict[str, Any]]) -> list[dict[str, Any]]:
    """Return all node instances across all chains, first-appearance order."""
    seen: set[str] = set()
    result: list[dict[str, Any]] = []
    for chain in chains:
        for node in chain["nodes"]:
            enum_name: str = node.get("enum_name", node["id"])
            if enum_name not in seen:
                seen.add(enum_name)
                result.append(node)
    return result


def external_nodes_for(
    chains: list[dict[str, Any]], target_id: str | list[str]
) -> list[dict[str, Any]]:
    """Return external node instances assigned to target_id (or any of several), in order."""
    target_ids = [target_id] if isinstance(target_id, str) else target_id
    return [n for tid in target_ids for n in nodes_for(chains, tid) if n.get("is_external")]


def cmake_target_name(module: str) -> str:
    """Return the CMake target for a module name.

    A bare name is in the ``dxrt`` namespace; ``<namespace>::<name>`` is used as given.
    """
    return module if "::" in module else f"dxrt::{module}"


def cmake_targets_for(chains: list[dict[str, Any]], target_id: str) -> list[str]:
    """Return sorted unique CMake target names for nodes assigned to target_id.

    Uses the component's ``cmake_module`` override when set, otherwise derives
    the name from the component ID (hyphens replaced with underscores). A bare
    name is in the ``dxrt`` namespace; ``<namespace>::<name>`` is used as given.
    """
    seen: set[str] = set()
    result: list[str] = []
    for node in nodes_for(chains, target_id):
        # External nodes link their framework module via the generated MODULE_DEPENDENCIES
        if node.get("is_external"):
            continue
        component = node.get("component") or {}
        build = component.get("build") or {}
        cmake_t = (build.get("cmake_module") or component.get("id", "")).replace("-", "_")
        if cmake_t:
            cmake_t = cmake_target_name(cmake_t)
        if cmake_t and cmake_t not in seen:
            seen.add(cmake_t)
            result.append(cmake_t)
    return sorted(result)


def cpp_designated(config: dict) -> str:
    """Render a config dict as C++ designated initializers.

    Keys are converted from kebab-case to snake_case. String values are quoted;
    bool values become true/false; numeric values are rendered as-is.
    """
    parts = []
    for k, v in config.items():
        field = k.replace("-", "_")
        if isinstance(v, bool):
            val = "true" if v else "false"
        elif isinstance(v, str) and v.startswith("0x"):
            val = v
        elif isinstance(v, str):
            val = f'"{v}"'
        else:
            val = str(v)
        parts.append(f".{field} = {val}")
    return ", ".join(parts)


def register_filters(env: Environment) -> None:
    """Register naming and collection filters on a Jinja2 Environment."""
    env.filters["pascal_case"] = pascal_case
    env.filters["snake_case"] = snake_case
    env.filters["id_normalize"] = id_normalize
    env.filters["nodes_for"] = nodes_for
    env.filters["all_nodes"] = all_nodes
    env.filters["chains_for"] = chains_for
    env.filters["cmake_target_name"] = cmake_target_name
    env.filters["cmake_targets_for"] = cmake_targets_for
    env.filters["external_nodes_for"] = external_nodes_for
    env.filters["cpp_designated"] = cpp_designated
    env.filters["basename"] = lambda p: Path(p).name
    env.filters["dirname"] = lambda p: str(Path(p).parent)
    env.tests["containing"] = lambda value, substring: substring in value
