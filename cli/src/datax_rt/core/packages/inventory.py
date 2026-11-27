# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Derivation of a package's public resources from its target and module descriptors."""

from __future__ import annotations

from dataclasses import dataclass
from typing import TYPE_CHECKING

from datax_rt.core.yaml import loads

from .errors import PackageError
from .manifest import PackageProvides

if TYPE_CHECKING:
    from collections.abc import Mapping
    from pathlib import Path


@dataclass(frozen=True, slots=True)
class DescriptorInventory:
    """Scans the descriptor trees of one package; a ``None`` directory contributes nothing."""

    targets_dir: Path | None = None
    modules_dir: Path | None = None

    def derive(self) -> PackageProvides:
        """Return the sorted targets, nodes and capabilities the descriptors declare.

        Raises:
            PackageError: A descriptor cannot be read or parsed.
        """
        targets: set[str] = set()
        nodes: set[str] = set()
        capabilities: set[str] = set()
        if self.targets_dir is not None:
            targets, found = self._scan_targets(self.targets_dir)
            capabilities.update(found)
        if self.modules_dir is not None:
            nodes, found = self._scan_modules(self.modules_dir)
            capabilities.update(found)
        return PackageProvides(
            nodes=tuple(sorted(nodes)),
            targets=tuple(sorted(targets)),
            capabilities=tuple(sorted(capabilities)),
        )

    def _scan_targets(self, targets_dir: Path) -> tuple[set[str], set[str]]:
        targets: set[str] = set()
        capabilities: set[str] = set()
        for soc_path in sorted(targets_dir.rglob("soc.yaml")):
            targets.add(soc_path.parent.name)
            soc = self._load(soc_path)
            if not isinstance(soc, dict):
                raise PackageError(f"Package descriptor '{soc_path}' must contain a mapping")
            capabilities.update(self._runtimes(soc))
            capabilities.update(self._toolchains(soc))
        return targets, capabilities

    def _scan_modules(self, modules_dir: Path) -> tuple[set[str], set[str]]:
        nodes: set[str] = set()
        capabilities: set[str] = set()
        for descriptor in sorted(
            path for pattern in ("*.yaml", "*.yml") for path in modules_dir.rglob(pattern)
        ):
            data = self._load(descriptor)
            # Arbitrary YAML under the modules tree is not necessarily a component descriptor.
            if not isinstance(data, dict) or data.get("type") != "node":
                continue
            node_id = data.get("id")
            if isinstance(node_id, str) and node_id:
                nodes.add(node_id)
            capabilities.update(self._runtimes(data))
        return nodes, capabilities

    @staticmethod
    def _load(path: Path) -> object:
        try:
            return loads(path.read_text(encoding="utf-8"), source=str(path))
        except (OSError, ValueError) as exc:
            raise PackageError(f"Cannot parse package descriptor '{path}': {exc}") from exc

    @classmethod
    def _toolchains(cls, soc: Mapping[str, object]) -> set[str]:
        found: set[str] = set()
        subsystems = soc.get("subsystems")
        if not isinstance(subsystems, dict):
            return found
        for subsystem in subsystems.values():
            toolchain = subsystem.get("toolchain") if isinstance(subsystem, dict) else None
            if isinstance(toolchain, dict):
                found.update(str(value) for value in toolchain if value)
            elif isinstance(toolchain, list):
                found.update(str(value) for value in toolchain if isinstance(value, str) and value)
        return found

    @classmethod
    def _runtimes(cls, data: Mapping[str, object]) -> set[str]:
        found: set[str] = set()
        for key in ("runtime", "runtimes", "platform", "platforms"):
            found.update(cls._strings(data.get(key)))
        return found

    @staticmethod
    def _strings(value: object) -> set[str]:
        if isinstance(value, str):
            return {value}
        if isinstance(value, list | tuple | set):
            return {item for item in value if isinstance(item, str) and item}
        return set()
