# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Where a package keeps its resources: conventional defaults, overrides and what exists."""

from __future__ import annotations

from dataclasses import dataclass, fields
from typing import TYPE_CHECKING

from .errors import PackageError

if TYPE_CHECKING:
    from collections.abc import Mapping
    from pathlib import Path

    from .identifiers import DiscoverySource


@dataclass(frozen=True, slots=True)
class LocatedLayout:
    """Resource paths of one package checkout; ``None`` means the resource does not exist."""

    targets: Path | None
    modules: Path | None
    examples: Path | None
    tests: Path | None
    docs: Path | None
    cmake_presets: Path | None


@dataclass(frozen=True, slots=True)
class PackageLayout:
    """Package-relative resource locations; a manifest ``layout`` block overrides them."""

    targets: str = "targets"
    modules: str = "modules"
    examples: str = "examples"
    tests: str = "tests"
    docs: str = "doc"
    cmake_presets: str = "CMakePresets.json"

    @classmethod
    def parse(cls, raw: Mapping[str, object], *, label: str) -> PackageLayout:
        """Parse a manifest ``layout`` mapping, rejecting unknown keys and non-path values.

        *label* names the manifest in diagnostics, e.g. ``Explicit package manifest 'x.yaml'``.
        """
        # Manifest keys are the field names spelled with dashes, e.g. ``cmake-presets``.
        known = {field.name.replace("_", "-"): field.name for field in fields(cls)}
        values: dict[str, str] = {}
        for key, value in raw.items():
            field_name = known.get(key) if isinstance(key, str) else None
            if field_name is None:
                raise PackageError(
                    f"{label} has unknown layout key {key!r}; expected one of: "
                    + ", ".join(sorted(known))
                )
            if not isinstance(value, str) or not value.strip():
                raise PackageError(f"{label} layout '{key}' must be a nonempty string")
            values[field_name] = value
        return cls(**values)

    def locate(self, root: Path, source: DiscoverySource) -> LocatedLayout:
        """Resolve each location beneath *root* and keep only those that exist.

        Raises:
            PackageError: A location resolves outside *root*.
        """
        targets = self._resolve(root, self.targets, "targets", source)
        modules = self._resolve(root, self.modules, "modules", source)
        examples = self._resolve(root, self.examples, "examples", source)
        tests = self._resolve(root, self.tests, "tests", source)
        docs = self._resolve(root, self.docs, "docs", source)
        presets = self._resolve(root, self.cmake_presets, "cmake-presets", source)
        return LocatedLayout(
            targets=targets if targets.is_dir() else None,
            modules=modules if (modules / "CMakeLists.txt").is_file() else None,
            examples=examples if examples.is_dir() else None,
            tests=tests if (tests / "CMakeLists.txt").is_file() else None,
            docs=docs if docs.is_dir() else None,
            cmake_presets=presets if presets.is_file() else None,
        )

    @staticmethod
    def _resolve(root: Path, value: str, key: str, source: DiscoverySource) -> Path:
        resolved = (root / value).resolve()
        if not resolved.is_relative_to(root):
            raise PackageError(
                f"{source.capitalize()} package layout '{key}' "
                "must resolve beneath the package root"
            )
        return resolved
