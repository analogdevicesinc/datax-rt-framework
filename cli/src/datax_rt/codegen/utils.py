# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from pathlib import Path
from typing import Any

from datax_rt.codegen.constants import EXTERNAL_COMPONENT_ID
from datax_rt.codegen.filters import pascal_case
from datax_rt.component.registry import ComponentRegistry


def _algo_dest_relpath(path: str) -> str:
    """Destination of a resolved source/header, relative to the target output dir.

    Sources/headers are copied into the generated app tree under their parent
    directory's name (e.g. ``/tmp/abs_alg/gain_param.c`` -> ``abs_alg/gain_param.c``),
    so this must match the layout ``copy_external_sources`` (generate.py) writes.
    """
    p = Path(path)
    return f"{p.parent.name}/{p.name}"


def _enrich_external_node(node: dict[str, Any], component: dict[str, Any]) -> None:
    """Split an external node's parameters into algorithm config and runtime tunables.

    An external node is configured like any other node: all of its parameters are
    declared in ``external_node.yaml``. The ``algo-params`` list names the tunable
    algorithm globals; only those flow as runtime ParameterValues. The remaining
    parameters describe the algorithm (sources, symbols, ...) and are read directly
    by the templates via ``node["external"]``.
    """
    params_map: dict[str, Any] = dict(node.get("parameters") or {})

    params_map["sources"] = [_algo_dest_relpath(s) for s in (params_map.get("sources") or [])]
    if "headers" in params_map:
        params_map["headers"] = [_algo_dest_relpath(h) for h in (params_map["headers"] or [])]

    # The full parameter map is the algorithm description the templates read from.
    node["external"] = params_map
    # Only the tunable globals named in algo-params become runtime ParameterValues.
    tunables = list(params_map.get("algo-params") or [])
    node["parameters"] = {name: params_map[name] for name in tunables if name in params_map}

    element_type = params_map.get("element-type", "double")
    base_class = (component.get("build") or {}).get("class_name") or "ExternalNode"
    node["class_name"] = f"{base_class}<{element_type}>"


def _dts_string(value: object) -> str:
    """Return *value* as a quoted DTS string, escaping backslashes and quotes."""
    escaped = str(value).replace("\\", "\\\\").replace('"', '\\"')
    return f'"{escaped}"'


def _format_dt_property(name: str, value: object, param_type: str) -> str:
    """Return a formatted DTS property assignment line."""
    if param_type == "bool":
        return f"\t\t{name};" if value else ""
    if param_type == "int":
        return f"\t\t{name} = <{value}>;"
    if param_type == "uint_array":
        items = value if isinstance(value, list) else [value]
        return f"\t\t{name} = <{' '.join(str(i) for i in items)}>;"
    if param_type == "string_array":
        items = value if isinstance(value, list) else [value]
        return f"\t\t{name} = {', '.join(_dts_string(i) for i in items)};"
    return f"\t\t{name} = {_dts_string(value)};"


def _build_dt_properties(
    params: dict[str, Any],
    definitions: list[dict[str, Any]],
) -> list[str]:
    """Return pre-formatted DTS property lines for all params with known types."""
    type_map = {d["id"]: d["type"] for d in definitions}
    lines: list[str] = []
    for name, value in params.items():
        if name == "node-id":
            continue  # injected by codegen as the framework enum index
        param_type = type_map.get(name)
        if param_type is None:
            continue
        line = _format_dt_property(name, value, param_type)
        if line:
            lines.append(line)
    return lines


def _resolve_header(
    header: str | dict[str, str] | None, platform: str | None, component_id: str = ""
) -> str | None:
    """Return the header to include on *platform*.

    A string applies to every platform; a mapping lists one header per platform.

    Raises:
        ValueError: *header* is a mapping with no entry for the known *platform*.
    """
    if not isinstance(header, dict):
        return header
    if platform is None:
        return None
    if platform not in header:
        raise ValueError(
            f"component '{component_id}' has no header for platform '{platform}' "
            f"(declared: {sorted(header)})"
        )
    return header[platform]


def _attach_bindings(
    node: dict[str, Any],
    registry: ComponentRegistry,
    instance: int,
    global_index: int,
    platform: str | None = None,
) -> None:
    """Attach the component descriptor, include header, enum name and indices."""
    node_id = node["id"]
    descriptor = registry.get(node_id)
    node["component"] = descriptor.model_dump() if descriptor is not None else None
    node["include"] = (
        _resolve_header(descriptor.build.header, platform, node_id) if descriptor else None
    )
    node["dts_bindings"] = (
        [b.model_dump() for b in descriptor.dts_bindings] if descriptor is not None else []
    )
    node["dt_properties"] = (
        _build_dt_properties(
            node.get("parameters") or {},
            [d.model_dump() for d in descriptor.parameters.definitions or []]
            if descriptor and descriptor.parameters
            else [],
        )
        if descriptor is not None and descriptor.dts_bindings
        else []
    )
    node_params = node.get("parameters") or {}
    node["required_peripherals"] = (
        [
            cond.enable
            for cond in descriptor.requires_peripherals
            if all(node_params.get(k) == v for k, v in cond.when.items())
        ]
        if descriptor is not None
        else []
    )
    node["enum_name"] = "Node" + pascal_case(node_id)
    node["instance"] = instance
    node["enum_index"] = global_index


def _enrich_nodes(
    chains: list[dict[str, Any]],
    registry: ComponentRegistry,
    platform: str | None = None,
    targets: list[dict[str, Any]] | None = None,
) -> None:
    """Attach C++ bindings, enum names, and unique IDs onto each node dict in-place.

    A node's include header is resolved for the platform of its own target: the target's
    ``platform`` override, else the chain-wide *platform*.
    """
    target_platforms = {
        str(t["id"]): str(t["platform"]) for t in targets or [] if t.get("platform")
    }
    instance_count: dict[str, int] = {}
    global_index = 0

    for chain in chains:
        for node in chain["nodes"]:
            node_id = node["id"]
            instance_count[node_id] = instance_count.get(node_id, 0) + 1
            node_target = node.get("target") or chain.get("target")
            node_platform = target_platforms.get(node_target, platform) if node_target else platform
            _attach_bindings(node, registry, instance_count[node_id], global_index, node_platform)
            global_index += 1

    _suffix_repeated_enum_names(chains)

    # External enrichment runs last so per-instance tags use the final enum_name
    # (which carries the instance suffix when an id appears more than once).
    for chain in chains:
        for node in chain["nodes"]:
            node["is_external"] = node["id"] == EXTERNAL_COMPONENT_ID
            if node["is_external"] and node["component"] is not None:
                _enrich_external_node(node, node["component"])


def _suffix_repeated_enum_names(chains: list[dict[str, Any]]) -> None:
    """Append the instance number to enum names for component ids used more than once."""
    id_total: dict[str, int] = {}
    for chain in chains:
        for node in chain["nodes"]:
            id_total[node["id"]] = id_total.get(node["id"], 0) + 1

    for chain in chains:
        for node in chain["nodes"]:
            node_id = node["id"]
            if id_total[node_id] > 1:
                node["enum_name"] = f"Node{pascal_case(node_id)}{node['instance']}"
