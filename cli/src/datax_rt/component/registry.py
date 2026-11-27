# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component registry."""

from __future__ import annotations

__all__ = ["ComponentRegistry", "registration_key"]

import difflib
import logging
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path

from datax_rt.core.enums import Platform
from datax_rt.schemas.v1.component.model import ComponentModel

logger = logging.getLogger(__name__)


@dataclass(frozen=True)
class _Entry:
    descriptor: ComponentModel
    source_file: Path | None


def registration_key(descriptor: ComponentModel) -> str:
    """Return the key under which a descriptor is registered."""
    if descriptor.template is not None and descriptor.template.aliases is not None:
        return next(iter(descriptor.template.aliases))
    return descriptor.id


class ComponentRegistry:
    """Registry of component descriptors."""

    def __init__(self) -> None:
        self._entries: dict[str, _Entry] = {}
        self._ports: dict[str, _Entry] = {}
        self._links: dict[str, _Entry] = {}

    def register(
        self,
        descriptor: ComponentModel,
        source_file: Path | None = None,
    ) -> None:
        """Register a component descriptor.

        Ports and links go into separate namespaces; nodes use the existing
        ``_entries`` dict. The registration key is the descriptor id.
        """
        from datax_rt.core.enums import ComponentType

        if descriptor.type == ComponentType.PORT:
            self._register_in(self._ports, descriptor, source_file, "Port")
        elif descriptor.type == ComponentType.LINK:
            self._register_in(self._links, descriptor, source_file, "Link")
        else:
            name = registration_key(descriptor)
            self._register_in(self._entries, descriptor, source_file, "Component", key=name)

    def _register_in(
        self,
        store: dict[str, _Entry],
        descriptor: ComponentModel,
        source_file: Path | None,
        kind: str,
        key: str | None = None,
    ) -> None:
        name = key if key is not None else descriptor.id
        if name in store:
            logger.warning(
                "%s '%s' already registered at %s; skipping duplicate from %s",
                kind,
                name,
                store[name].source_file or "<unknown>",
                source_file or "<unknown>",
            )
            return
        store[name] = _Entry(descriptor=descriptor, source_file=source_file)

    def get(self, name: str) -> ComponentModel | None:
        """Retrieve a registered component descriptor by name, or None if not found."""
        entry = self._entries.get(name)
        return entry.descriptor if entry is not None else None

    def __getitem__(self, id: str) -> ComponentModel:  # noqa: A002
        """Return the descriptor for *id*. Raises KeyError if not registered."""
        try:
            return self._entries[id].descriptor
        except KeyError:
            raise KeyError(f"Unknown component: '{id}'") from None

    def suggest(self, name: str, n: int = 3) -> list[str]:
        """Return up to *n* fuzzy suggestions for an unknown component name."""
        return difflib.get_close_matches(name, self._entries.keys(), n=n, cutoff=0.6)

    def get_source_path(self, name: str) -> Path | None:
        """Return the YAML file path for a registered component, or None."""
        entry = self._entries.get(name)
        return entry.source_file if entry is not None else None

    def get_port(self, id: str) -> ComponentModel | None:  # noqa: A002
        """Return a port descriptor by id, or None."""
        entry = self._ports.get(id)
        return entry.descriptor if entry is not None else None

    def get_link(self, id: str) -> ComponentModel | None:  # noqa: A002
        """Return a link descriptor by id, or None."""
        entry = self._links.get(id)
        return entry.descriptor if entry is not None else None

    def find_port(self, transport: str, platform: Platform) -> ComponentModel:
        """Return the unique port descriptor for (transport, platform).

        Raises:
            ValueError: if no port matches, or more than one matches.
        """
        candidates = [
            e.descriptor
            for e in self._ports.values()
            if e.descriptor.port is not None
            and transport in e.descriptor.port.transports
            and platform in e.descriptor.port.platforms
        ]
        if len(candidates) == 1:
            return candidates[0]
        if not candidates:
            registered = [e.descriptor.id for e in self._ports.values()]
            raise ValueError(
                f"no port for transport '{transport}' on platform '{platform}' "
                f"(registered ports: {registered})"
            )
        raise ValueError(
            f"transport '{transport}' on '{platform}' is served by multiple ports: "
            f"{[c.id for c in candidates]} — pin one with ports.<slot>.port in the SoC profile"
        )

    def __len__(self) -> int:
        return len(self._entries)

    def __contains__(self, name: object) -> bool:
        return name in self._entries

    def __iter__(self) -> Iterator[ComponentModel]:
        return (e.descriptor for e in self._entries.values())

    def items(self) -> Iterator[tuple[str, ComponentModel]]:
        """Yield (registered_name, descriptor) pairs."""
        return ((k, e.descriptor) for k, e in self._entries.items())

    def load(self, path: Path) -> list[ComponentModel]:
        """Load, validate, transform, and register component(s) from a YAML file."""
        from datax_rt.component.loader import load_component

        path = path.resolve()
        components = load_component(path)
        for component in components:
            self.register(component, source_file=path)
        return components

    @property
    def components(self) -> frozenset[str]:
        """All registered component names."""
        return frozenset(self._entries.keys())
