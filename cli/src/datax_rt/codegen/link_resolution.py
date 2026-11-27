# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Link resolution: resolve LinkPlan from chain model, registry, and SoC catalog."""

from __future__ import annotations

__all__ = [
    "LinkPlan",
    "ResolvedEndpoint",
    "ResolvedLink",
    "ResolvedPort",
    "resolve_links",
]

import dataclasses
from dataclasses import asdict, dataclass
from typing import Any

from datax_rt.component.registry import ComponentRegistry
from datax_rt.core.enums import Platform, TargetRole
from datax_rt.core.host import HOST_FAMILY
from datax_rt.core.models import parse_target_parts
from datax_rt.schemas.v1.chain.app_link import AppLinkModel, EndpointOverride
from datax_rt.schemas.v1.chain.model import SignalChainModel
from datax_rt.schemas.v1.component.model import ComponentModel
from datax_rt.schemas.v1.target.soc import LinkProfile, SocCatalog

ConfigValue = str | int | float | bool


@dataclass(frozen=True)
class ResolvedPort:
    """A resolved port slot: descriptor metadata and merged configuration."""

    slot: str
    descriptor_id: str
    class_name: str
    header: str
    factory: str
    cmake_module: str
    config: dict[str, ConfigValue]

    def as_dict(self) -> dict[str, Any]:
        """Return a plain dict representation."""
        return asdict(self)


@dataclass(frozen=True)
class ResolvedEndpoint:
    """One side of a resolved link: link descriptor metadata, config, and ports."""

    target_id: str
    peer_id: str
    platform: str
    link_descriptor_id: str
    link_class: str
    link_header: str
    cmake_module: str
    link_config: dict[str, ConfigValue]
    ports: tuple[ResolvedPort, ...]

    def as_dict(self) -> dict[str, Any]:
        """Return a plain dict representation with ports as a list."""
        d = asdict(self)
        d["ports"] = [p.as_dict() for p in self.ports]
        return d


@dataclass(frozen=True)
class ResolvedLink:
    """A fully resolved link between two endpoints."""

    profile_id: str
    a: ResolvedEndpoint
    b: ResolvedEndpoint


@dataclass(frozen=True)
class LinkPlan:
    """The complete set of resolved links and topology for a signal chain."""

    links: tuple[ResolvedLink, ...]
    topology: tuple[tuple[str, str], ...]

    def endpoints_for(self, target_id: str) -> tuple[ResolvedEndpoint, ...]:
        """Return all endpoints where this target is one side of the link."""
        result: list[ResolvedEndpoint] = []
        for link in self.links:
            if link.a.target_id == target_id:
                result.append(link.a)
            elif link.b.target_id == target_id:
                result.append(link.b)
        return tuple(result)

    def headers_for(self, target_id: str) -> tuple[str, ...]:
        """Return deduplicated link and port headers needed by this target."""
        seen: list[str] = []
        for ep in self.endpoints_for(target_id):
            if ep.link_header not in seen:
                seen.append(ep.link_header)
            for p in ep.ports:
                if p.header not in seen:
                    seen.append(p.header)
        return tuple(seen)

    def cmake_modules_for(self, target_id: str) -> tuple[str, ...]:
        """Return deduplicated CMake module names needed by this target."""
        seen: list[str] = []
        for ep in self.endpoints_for(target_id):
            if ep.cmake_module not in seen:
                seen.append(ep.cmake_module)
            for p in ep.ports:
                if p.cmake_module not in seen:
                    seen.append(p.cmake_module)
        return tuple(seen)


def _subsystem_key(target_str: str) -> str:
    """Return the 'soc/subsystem' key used in soc.yaml from a 'board/soc/subsystem' string."""
    board, soc, subsystem = parse_target_parts(target_str)
    if board == HOST_FAMILY:
        return subsystem
    return f"{soc}/{subsystem}"


def _descriptor_defaults(descriptor_model: ComponentModel) -> dict[str, Any]:
    """Extract default values from a ComponentModel's parameters.definitions."""
    defaults: dict[str, Any] = {}
    if descriptor_model.parameters is None:
        return defaults
    for defn in descriptor_model.parameters.definitions or []:
        if defn.default is not None:
            defaults[defn.id] = defn.default
    return defaults


def _merge_settings(
    descriptor_defaults: dict[str, Any],
    soc_settings: dict[str, Any],
    app_link_settings: dict[str, Any],
    app_endpoint_settings: dict[str, Any],
) -> dict[str, Any]:
    merged: dict[str, Any] = {}
    merged.update(descriptor_defaults)
    merged.update(soc_settings)
    merged.update(app_link_settings)
    merged.update(app_endpoint_settings)
    return merged


def _find_app_link(model: SignalChainModel, id_a: str, id_b: str) -> AppLinkModel | None:
    for app_link in model.links:
        a, b = app_link.between
        if {a, b} == {id_a, id_b}:
            return app_link
    return None


def _soc_name(target_str: str) -> str:
    """Return the soc segment from a 'board/soc/subsystem' string."""
    _board, soc, _sub = parse_target_parts(target_str)
    return soc


def _compatible_profiles(
    profiles_a: list[LinkProfile], profiles_b: list[LinkProfile]
) -> list[LinkProfile]:
    """Return profiles from A that have a matching id+link+per-slot-transport in B."""
    b_by_id = {p.id: p for p in profiles_b}
    result: list[LinkProfile] = []
    for pa in profiles_a:
        pb = b_by_id.get(pa.id)
        if pb is None or pa.link != pb.link:
            continue
        all_slots = set(pa.ports) | set(pb.ports)
        if any(
            (pa.ports[s].transport if s in pa.ports else None)
            != (pb.ports[s].transport if s in pb.ports else None)
            for s in all_slots
            if (pa.ports[s].transport if s in pa.ports else None) is not None
            and (pb.ports[s].transport if s in pb.ports else None) is not None
        ):
            continue
        result.append(pa)
    return result


def _validate_settings(config: dict[str, Any], descriptor: ComponentModel, context: str) -> None:
    """Raise if config has unknown keys or is missing required parameter values."""
    if descriptor.parameters is None:
        if config:
            raise ValueError(
                f"{context}: unexpected settings {sorted(config)!r} — descriptor has no parameters"
            )
        return
    defined = {defn.id for defn in descriptor.parameters.definitions or []}
    unknown = sorted(set(config) - defined)
    if unknown:
        raise ValueError(f"{context}: unknown settings {unknown!r}")
    missing = [
        defn.id
        for defn in (descriptor.parameters.definitions or [])
        if defn.default is None and defn.id not in config
    ]
    if missing:
        raise ValueError(f"{context}: missing required settings {missing!r}")


def _apply_hex_format(config: dict[str, Any], descriptor: ComponentModel) -> None:
    """Convert hex-formatted parameter values to '0x...' strings in-place."""
    if not descriptor.parameters:
        return
    for defn in descriptor.parameters.definitions or []:
        if getattr(defn, "format", None) == "hex" and defn.id in config:
            config[defn.id] = f"0x{config[defn.id]:04X}"


def _resolve_port_for_slot(
    slot: str,
    profile: LinkProfile,
    platform: Platform,
    registry: ComponentRegistry,
    app_ep_override: EndpointOverride,
    target_id: str,
) -> ResolvedPort:
    """Resolve a single port slot into a ResolvedPort."""
    slot_profile = profile.ports.get(slot)
    transport = slot_profile.transport if slot_profile else None
    pinned_port_id = slot_profile.port if slot_profile else None
    soc_port_settings = slot_profile.settings if slot_profile else {}

    if pinned_port_id is not None:
        port_descriptor = registry.get_port(pinned_port_id)
        if port_descriptor is None:
            raise ValueError(f"Pinned port descriptor '{pinned_port_id}' not found in registry")
    elif transport is not None:
        port_descriptor = registry.find_port(transport, platform)
    else:
        raise ValueError(
            f"Slot '{slot}' in profile '{profile.id}' for target '{target_id}' "
            f"has no transport or pinned port"
        )

    port_defaults = _descriptor_defaults(port_descriptor)
    app_port_settings = app_ep_override.ports.get(slot, {})
    port_config = _merge_settings(port_defaults, soc_port_settings, {}, app_port_settings)
    _validate_settings(
        port_config,
        port_descriptor,
        f"port '{port_descriptor.id}' slot '{slot}' for target '{target_id}'",
    )
    _apply_hex_format(port_config, port_descriptor)

    return ResolvedPort(
        slot=slot,
        descriptor_id=port_descriptor.id,
        class_name=port_descriptor.build.class_name or "",
        header=str(port_descriptor.build.header or ""),
        factory=port_descriptor.build.factory,
        cmake_module=port_descriptor.build.cmake_module or "",
        config=port_config,
    )


def _resolve_endpoint(
    target_id: str,
    peer_id: str,
    platform: Platform,
    profile: LinkProfile,
    registry: ComponentRegistry,
    app_link: AppLinkModel | None,
    _peer_profile: LinkProfile | None,
) -> ResolvedEndpoint:
    link_descriptor = registry.get_link(profile.link)
    if link_descriptor is None:
        raise ValueError(
            f"Link descriptor '{profile.link}' not found in registry "
            f"(needed for target '{target_id}' profile '{profile.id}')"
        )

    link_defaults = _descriptor_defaults(link_descriptor)
    soc_link_settings = profile.settings
    app_both_settings = app_link.settings if app_link else {}
    app_ep_override = (
        app_link.endpoints.get(target_id) if app_link else None
    ) or EndpointOverride()
    app_ep_settings = app_ep_override.settings
    link_config = _merge_settings(
        link_defaults, soc_link_settings, app_both_settings, app_ep_settings
    )
    _validate_settings(
        link_config, link_descriptor, f"link '{profile.link}' for target '{target_id}'"
    )
    _apply_hex_format(link_config, link_descriptor)

    link_ports = link_descriptor.link.ports if link_descriptor.link else []
    ports: list[ResolvedPort] = [
        _resolve_port_for_slot(slot, profile, platform, registry, app_ep_override, target_id)
        for slot in link_ports
    ]

    return ResolvedEndpoint(
        target_id=target_id,
        peer_id=peer_id,
        platform=str(platform),
        link_descriptor_id=link_descriptor.id,
        link_class=link_descriptor.build.class_name or "",
        link_header=str(link_descriptor.build.header or ""),
        cmake_module=link_descriptor.build.cmake_module or "",
        link_config=link_config,
        ports=tuple(ports),
    )


def _validate_soc_profiles(
    socs: SocCatalog,
    registry: ComponentRegistry,
    target_ids: list[str],
    target_map: dict[str, Any],
) -> None:
    """Validate that soc profiles reference known link descriptors and valid slot names."""
    for tid in target_ids:
        key = _subsystem_key(target_map[tid].target)
        for profile in socs.profiles_for(key):
            link_desc = registry.get_link(profile.link)
            if link_desc is None:
                raise ValueError(
                    f"SoC profile '{profile.id}' for target '{tid}' references "
                    f"unknown link descriptor '{profile.link}'"
                )
            declared_slots = set(link_desc.link.ports if link_desc.link else {})
            unknown_slots = set(profile.ports) - declared_slots
            if unknown_slots:
                raise ValueError(
                    f"SoC profile '{profile.id}' for target '{tid}' references "
                    f"unknown slot(s) {sorted(unknown_slots)!r} "
                    f"(link '{profile.link}' declares: {sorted(declared_slots)!r})"
                )


def _is_on_chip(profile: LinkProfile, registry: ComponentRegistry) -> bool:
    """Return True if *profile*'s link descriptor only works between cores of one chip."""
    descriptor = registry.get_link(profile.link)
    return (
        descriptor is not None
        and descriptor.link is not None
        and descriptor.link.reach == "on-chip"
    )


def _select_profiles(
    id_a: str,
    id_b: str,
    profiles_a: list[LinkProfile],
    profiles_b: list[LinkProfile],
    target_a_str: str,
    target_b_str: str,
    app_link: AppLinkModel | None,
    registry: ComponentRegistry,
) -> tuple[LinkProfile, LinkProfile]:
    """Select compatible link profiles for a pair, respecting app-level overrides."""
    ep_a_override = app_link.endpoints.get(id_a) if app_link else None
    ep_b_override = app_link.endpoints.get(id_b) if app_link else None
    use_a = (ep_a_override.use if ep_a_override else None) or (app_link.use if app_link else None)
    use_b = (ep_b_override.use if ep_b_override else None) or (app_link.use if app_link else None)
    different_soc = _soc_name(target_a_str) != _soc_name(target_b_str)

    if use_a is not None or use_b is not None:
        req_a = use_a or use_b
        req_b = use_b or use_a
        profile_a = next((p for p in profiles_a if p.id == req_a), None)
        profile_b = next((p for p in profiles_b if p.id == req_b), None)
        if profile_a is None:
            raise ValueError(
                f"link '{req_a}' requested for {id_a} ↔ {id_b} but "
                f"'{id_a}' offers: {[p.id for p in profiles_a]}"
            )
        if profile_b is None:
            raise ValueError(
                f"link '{req_b}' requested for {id_a} ↔ {id_b} but "
                f"'{id_b}' offers: {[p.id for p in profiles_b]}"
            )
        if profile_a.link != profile_b.link:
            raise ValueError(
                f"link for {id_a} ↔ {id_b}: both sides must use the same link descriptor "
                f"('{id_a}' profile '{req_a}' → '{profile_a.link}', "
                f"'{id_b}' profile '{req_b}' → '{profile_b.link}')"
            )
        if different_soc and _is_on_chip(profile_a, registry):
            raise ValueError(
                f"link '{req_a}' for {id_a} ↔ {id_b} is on-chip, but the targets are on "
                f"different SoCs ('{target_a_str}', '{target_b_str}')"
            )
        return profile_a, profile_b

    compatible = _compatible_profiles(profiles_a, profiles_b)
    if different_soc:
        compatible = [p for p in compatible if not _is_on_chip(p, registry)]
    if not compatible:
        raise ValueError(
            f"{id_a} ↔ {id_b}: no common link profile "
            f"({id_a}: {[p.id for p in profiles_a]}; "
            f"{id_b}: {[p.id for p in profiles_b]})"
        )
    if len(compatible) > 1:
        raise ValueError(
            f"{id_a} ↔ {id_b}: ambiguous link profiles {[p.id for p in compatible]!r} — "
            f"specify 'use:' to select one"
        )
    profile_a = compatible[0]
    profile_b = next(p for p in profiles_b if p.id == profile_a.id)
    return profile_a, profile_b


def _negotiate_baud(
    ep_a: ResolvedEndpoint, ep_b: ResolvedEndpoint
) -> tuple[ResolvedEndpoint, ResolvedEndpoint]:
    """Negotiate baud rate between two endpoints: pick highest common supported value."""
    slots_b = {p.slot: (i, p) for i, p in enumerate(ep_b.ports)}
    new_ports_a = list(ep_a.ports)
    new_ports_b = list(ep_b.ports)

    for i, port_a in enumerate(ep_a.ports):
        match = slots_b.get(port_a.slot)
        if match is None:
            continue
        j, port_b = match
        baud_a = port_a.config.get("baud")
        baud_b = port_b.config.get("baud")
        if baud_a is None or baud_b is None:
            continue
        options_a = baud_a if isinstance(baud_a, list) else [baud_a]
        options_b = baud_b if isinstance(baud_b, list) else [baud_b]
        common = sorted(set(options_a) & set(options_b), reverse=True)
        if not common:
            raise ValueError(
                f"No common baud rate between {ep_a.target_id} {sorted(options_a)} "
                f"and {ep_b.target_id} {sorted(options_b)}"
            )
        chosen = common[0]
        new_ports_a[i] = dataclasses.replace(port_a, config={**port_a.config, "baud": chosen})
        new_ports_b[j] = dataclasses.replace(port_b, config={**port_b.config, "baud": chosen})

    ep_a = dataclasses.replace(ep_a, ports=tuple(new_ports_a))
    ep_b = dataclasses.replace(ep_b, ports=tuple(new_ports_b))

    for ep, peer in ((ep_a, ep_b), (ep_b, ep_a)):
        for port in ep.ports:
            if isinstance(port.config.get("baud"), list):
                raise TypeError(
                    f"Baud rate for slot '{port.slot}' on '{ep.target_id}' is a list "
                    f"{port.config['baud']} but '{peer.target_id}' has no baud to negotiate "
                    f"against. Set a single baud value in the SoC profile."
                )

    return ep_a, ep_b


def _check_reachability(
    topology: list[tuple[str, str]],
    parent_id: str,
    all_targets: list[Any],
) -> None:
    """Raise if any target is not reachable from the parent via the topology."""
    reachable: set[str] = {parent_id}
    while True:
        prev = len(reachable)
        for a, b in topology:
            if a in reachable:
                reachable.add(b)
            if b in reachable:
                reachable.add(a)
        if len(reachable) == prev:
            break
    for t in all_targets:
        if t.id not in reachable:
            raise ValueError(f"target '{t.id}' is not reachable from parent '{parent_id}'")


def _check_link_pairs(pairs: list[tuple[str, str]]) -> None:
    """Raise if a link joins a target to itself or two targets are linked more than once."""
    seen: set[frozenset[str]] = set()
    for id_a, id_b in pairs:
        if id_a == id_b:
            raise ValueError(f"link between '{id_a}' and itself")
        if frozenset((id_a, id_b)) in seen:
            raise ValueError(f"'{id_a}' and '{id_b}' are linked more than once")
        seen.add(frozenset((id_a, id_b)))


def resolve_links(
    model: SignalChainModel,
    registry: ComponentRegistry,
    socs: SocCatalog,
) -> LinkPlan:
    """Resolve all link endpoints for a signal chain.

    Single-target chains return an empty plan (LocalLink fallback).
    """
    if len(model.targets) <= 1:
        return LinkPlan(links=(), topology=())

    target_map = {t.id: t for t in model.targets}
    parent_id = next(t.id for t in model.targets if t.role == TargetRole.PARENT)

    if model.links:
        pairs = [app_link.between for app_link in model.links]
        _check_link_pairs(pairs)
    else:
        child_ids = [t.id for t in model.targets if t.role != TargetRole.PARENT]
        pairs = [(parent_id, cid) for cid in child_ids]

    # If no SoC profiles are configured for any target, fall back to LocalLink
    has_any_profiles = any(
        socs.profiles_for(_subsystem_key(target_map[tid].target)) for pair in pairs for tid in pair
    )
    if not has_any_profiles and not model.links:
        return LinkPlan(links=(), topology=())

    _validate_soc_profiles(socs, registry, list(target_map), target_map)

    resolved_links: list[ResolvedLink] = []
    topology: list[tuple[str, str]] = []

    for id_a, id_b in pairs:
        if id_a not in target_map:
            raise ValueError(f"Link pair references unknown target '{id_a}'")
        if id_b not in target_map:
            raise ValueError(f"Link pair references unknown target '{id_b}'")

        t_a = target_map[id_a]
        t_b = target_map[id_b]
        platform_a = t_a.platform if t_a.platform is not None else model.platform
        platform_b = t_b.platform if t_b.platform is not None else model.platform

        profiles_a = socs.profiles_for(_subsystem_key(t_a.target))
        profiles_b = socs.profiles_for(_subsystem_key(t_b.target))
        app_link = _find_app_link(model, id_a, id_b)

        profile_a, profile_b = _select_profiles(
            id_a,
            id_b,
            profiles_a,
            profiles_b,
            t_a.target,
            t_b.target,
            app_link,
            registry,
        )

        ep_a = _resolve_endpoint(id_a, id_b, platform_a, profile_a, registry, app_link, profile_b)
        ep_b = _resolve_endpoint(id_b, id_a, platform_b, profile_b, registry, app_link, profile_a)
        ep_a, ep_b = _negotiate_baud(ep_a, ep_b)

        resolved_links.append(ResolvedLink(profile_id=profile_a.id, a=ep_a, b=ep_b))
        topology.append((id_a, id_b))

    _check_reachability(topology, parent_id, model.targets)

    return LinkPlan(links=tuple(resolved_links), topology=tuple(topology))
