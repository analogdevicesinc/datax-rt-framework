# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""A loaded package: identity, manifest, located resources, and the loader that builds it."""

from __future__ import annotations

import hashlib
from dataclasses import dataclass
from pathlib import Path
from stat import S_ISREG

from datax_rt.core.yaml import loads

from .errors import PackageError
from .identifiers import DiscoverySource, PackageName, PackageRoot
from .inventory import DescriptorInventory
from .manifest import PackageManifest


@dataclass(frozen=True, slots=True)
class Package:
    """Package identity, its validated manifest and resolved source-checkout layout."""

    root: PackageRoot
    manifest: PackageManifest
    targets_dir: Path | None
    modules_dir: Path | None
    examples_dir: Path | None
    tests_dir: Path | None
    docs_dir: Path | None
    cmake_presets_file: Path | None
    nodes: tuple[str, ...]
    targets: tuple[str, ...]
    capabilities: tuple[str, ...]

    @property
    def name(self) -> PackageName:
        """Package identifier from the manifest, defaulting to the directory name."""
        return self.manifest.name

    @property
    def version(self) -> str | None:
        """Declared package version, if any."""
        return self.manifest.version

    @property
    def title(self) -> str | None:
        """Human-readable title, if declared."""
        return self.manifest.title

    @property
    def description(self) -> str | None:
        """Short description, if declared."""
        return self.manifest.description

    @property
    def dependencies(self) -> tuple[PackageName, ...]:
        """Names of packages this package declares a dependency on."""
        return self.manifest.dependencies

    def provides_target_dir(self, soc_dir: Path) -> bool:
        """Return whether *soc_dir* is the package's targets directory or lies beneath it."""
        return self.targets_dir is not None and soc_dir.is_relative_to(self.targets_dir)

    def fingerprint_record(self) -> dict[str, object]:
        """Return the manifest and a content hash of every target and module file."""
        return {
            "name": self.name,
            "root": str(self.root),
            "manifest": self.manifest.fingerprint_record(),
            "files": [
                {
                    "path": str(path.relative_to(self.root)),
                    "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                }
                for directory in (self.targets_dir, self.modules_dir)
                if directory is not None
                for path in sorted(item for item in directory.rglob("*") if item.is_file())
            ],
        }


@dataclass(frozen=True, slots=True)
class PackageLoader:
    """Loads packages found through one discovery *source*; the source labels diagnostics."""

    source: DiscoverySource = "explicit"

    def load(self, root: Path) -> Package:
        """Resolve one package root, reading its manifest and layout conventions.

        Raises:
            PackageError: The manifest, a layout path or a package descriptor is invalid.
        """
        resolved = root.expanduser().resolve()
        manifest = self._read_manifest(resolved)
        located = manifest.layout.locate(resolved, self.source)
        derived = DescriptorInventory(located.targets, located.modules).derive()
        provides = manifest.provides.defaulting_to(derived)
        return Package(
            root=PackageRoot(resolved),
            manifest=manifest,
            targets_dir=located.targets,
            modules_dir=located.modules,
            examples_dir=located.examples,
            tests_dir=located.tests,
            docs_dir=located.docs,
            cmake_presets_file=located.cmake_presets,
            nodes=provides.nodes,
            targets=provides.targets,
            capabilities=provides.capabilities,
        )

    def _read_manifest(self, root: Path) -> PackageManifest:
        manifest_path = root / PackageManifest.FILENAME
        raw: object = {}
        try:
            manifest_stat = manifest_path.stat()
        except FileNotFoundError:
            manifest_stat = None
        except OSError as exc:
            raise PackageError(
                f"Cannot read {self.source} package manifest '{manifest_path}': {exc}"
            ) from exc
        if manifest_stat is not None:
            if not S_ISREG(manifest_stat.st_mode):
                raise PackageError(
                    f"{self.source.capitalize()} package manifest '{manifest_path}' "
                    "is not a regular file"
                )
            try:
                raw = loads(manifest_path.read_text(encoding="utf-8"), source=str(manifest_path))
            except (OSError, ValueError) as exc:
                raise PackageError(
                    f"Cannot parse {self.source} package manifest '{manifest_path}': {exc}"
                ) from exc
        return PackageManifest.parse(
            raw, root=root, source=self.source, manifest_path=manifest_path
        )
