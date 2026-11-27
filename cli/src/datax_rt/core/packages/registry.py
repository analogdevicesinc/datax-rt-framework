# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""The resolved package registry and its discovery-input fingerprint."""

from __future__ import annotations

import hashlib
import json
import logging
from dataclasses import dataclass, field
from typing import TYPE_CHECKING, ClassVar

if TYPE_CHECKING:
    from collections.abc import Iterable, Mapping, Sequence
    from pathlib import Path

    from .package import Package

_LOG = logging.getLogger("datax_rt.packages")


@dataclass(frozen=True, slots=True)
class Registry:
    """Resolved packages and optional build metadata for one resolver invocation.

    Discovery supplies packages and their input fingerprint. Build resolution can attach
    integration paths, variables and overridable defaults before encoding the same registry.
    The input fingerprint describes discovery inputs, not the selected build metadata.
    """

    packages: tuple[Package, ...]
    input_fingerprint: str
    cmake_integrations: Mapping[Path, Mapping[str, Sequence[Path]]] = field(default_factory=dict)
    variables: Mapping[str, str] | None = None
    defaults: Mapping[str, str] | None = None

    ARTIFACT_VERSION: ClassVar[int] = 1

    @classmethod
    def from_packages(cls, packages: Iterable[Package]) -> Registry:
        """Snapshot *packages*, fingerprinting their manifests and descriptor file contents."""
        ordered = tuple(packages)
        records = [package.fingerprint_record() for package in ordered]
        digest = hashlib.sha256(
            json.dumps(records, sort_keys=True, separators=(",", ":")).encode()
        ).hexdigest()
        return cls(packages=ordered, input_fingerprint=f"sha256:{digest}")

    def overridden_by(self, higher: Registry) -> Registry:
        """Return a snapshot where each package of *higher* replaces the same-named one here.

        The result is sorted by package name, like discovery output, and is fingerprinted anew.
        Metadata keys also prefer *higher*; integration paths for replaced roots are discarded.
        """
        merged = {package.name: package for package in self.packages}
        for package in higher.packages:
            lower = merged.get(package.name)
            if lower is not None and lower.root != package.root:
                _LOG.info(
                    "package '%s' at %s shadows the one at %s",
                    package.name,
                    package.root,
                    lower.root,
                )
            merged[package.name] = package
        snapshot = Registry.from_packages(sorted(merged.values(), key=lambda package: package.name))
        roots = {package.root for package in snapshot.packages}
        integrations = {
            root: paths
            for root, paths in {**self.cmake_integrations, **higher.cmake_integrations}.items()
            if root in roots
        }
        return Registry(
            snapshot.packages,
            snapshot.input_fingerprint,
            cmake_integrations=integrations,
            variables=(
                None
                if self.variables is None and higher.variables is None
                else {**(self.variables or {}), **(higher.variables or {})}
            ),
            defaults=(
                None
                if self.defaults is None and higher.defaults is None
                else {**(self.defaults or {}), **(higher.defaults or {})}
            ),
        )

    @property
    def target_roots(self) -> tuple[Path, ...]:
        """Return target descriptor roots in deterministic package order."""
        return tuple(package.targets_dir for package in self.packages if package.targets_dir)

    def to_json(self) -> dict[str, object]:
        """Encode the registry using the versioned configure-time JSON contract.

        This is distinct from ``RegistryDocument``: that document stores registration inputs,
        while this representation carries resolved packages and optional build results.
        """
        payload: dict[str, object] = {
            "artifact_version": self.ARTIFACT_VERSION,
            "input_fingerprint": self.input_fingerprint,
            "packages": [self._package_record(package) for package in self.packages],
        }
        if self.variables is not None:
            payload["variables"] = dict(self.variables)
        if self.defaults is not None:
            payload["defaults"] = dict(self.defaults)
        return payload

    def write(self, output_path: Path) -> Path:
        """Write the JSON representation, creating parent directories."""
        output_path.parent.mkdir(parents=True, exist_ok=True)
        output_path.write_text(json.dumps(self.to_json(), indent=2) + "\n", encoding="utf-8")
        return output_path

    def _package_record(self, package: Package) -> dict[str, object]:
        record: dict[str, object] = {
            "id": package.name,
            "root": str(package.root),
            "version": package.version,
            "layout": {
                "targets": self._text(package.targets_dir),
                "modules": self._text(package.modules_dir),
                "examples": self._text(package.examples_dir),
                "tests": self._text(package.tests_dir),
                "cmake_presets": self._text(package.cmake_presets_file),
            },
            "provides": {
                "nodes": list(package.nodes),
                "targets": list(package.targets),
                "capabilities": list(package.capabilities),
            },
        }
        integrations = self.cmake_integrations.get(package.root)
        if integrations is not None:
            record["integrations"] = {
                name: [str(path) for path in paths] for name, paths in integrations.items()
            }
        return record

    @staticmethod
    def _text(path: Path | None) -> str | None:
        return str(path) if path is not None else None
