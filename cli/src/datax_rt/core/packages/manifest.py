# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""The ``dxrt-package.yaml`` manifest: validated types and the reader that produces them."""

from __future__ import annotations

from dataclasses import asdict, dataclass, field
from typing import TYPE_CHECKING, ClassVar

from .errors import PackageError
from .extras import Extras
from .identifiers import PackageName
from .layout import PackageLayout

if TYPE_CHECKING:
    from collections.abc import Mapping
    from pathlib import Path

    from .identifiers import DiscoverySource


@dataclass(frozen=True, slots=True)
class PackageProvides:
    """Resources a package provides; empty means "derive from descriptors" in a manifest."""

    nodes: tuple[str, ...] = ()
    targets: tuple[str, ...] = ()
    capabilities: tuple[str, ...] = ()

    KEYS: ClassVar[tuple[str, ...]] = ("nodes", "targets", "capabilities")

    def defaulting_to(self, derived: PackageProvides) -> PackageProvides:
        """Return these declarations sorted, taking *derived* for every empty field."""
        return PackageProvides(
            nodes=tuple(sorted(self.nodes or derived.nodes)),
            targets=tuple(sorted(self.targets or derived.targets)),
            capabilities=tuple(sorted(self.capabilities or derived.capabilities)),
        )

    def to_json(self) -> dict[str, list[str]]:
        """Return the JSON object form."""
        return {key: list(getattr(self, key)) for key in self.KEYS}


@dataclass(frozen=True, slots=True)
class PackageManifest:
    """Validated contents of ``dxrt-package.yaml`` (or its conventional defaults).

    ``dependencies`` is syntax-checked here; whether the named packages exist is decided by
    :func:`resolve_package_dependencies`. ``extras`` holds uninterpreted top-level keys.
    """

    name: PackageName
    version: str | None = None
    title: str | None = None
    description: str | None = None
    layout: PackageLayout = field(default_factory=PackageLayout)
    provides: PackageProvides = field(default_factory=PackageProvides)
    dependencies: tuple[PackageName, ...] = ()
    extras: Extras = field(default_factory=Extras)

    FILENAME: ClassVar[str] = "dxrt-package.yaml"
    _KNOWN_KEYS: ClassVar[frozenset[str]] = frozenset(
        {"name", "version", "title", "description", "layout", "provides", "dependencies"}
    )

    @classmethod
    def parse(
        cls, raw: object, *, root: Path, source: DiscoverySource, manifest_path: Path
    ) -> PackageManifest:
        """Validate decoded manifest data; ``{}`` yields the conventional defaults.

        Raises:
            PackageError: A known field is malformed, or ``layout``/``provides``/
                ``dependencies`` contain unknown keys.
        """
        label = f"{source.capitalize()} package manifest '{manifest_path}'"
        if not isinstance(raw, dict):
            raise PackageError(f"{label} must contain a mapping")
        reader = ManifestReader(raw, root=root, source=source, label=label)
        name = reader.name()
        version = reader.version()
        layout = reader.layout()
        return cls(
            name=name,
            version=version,
            title=reader.optional_string("title"),
            description=reader.optional_string("description"),
            layout=layout,
            provides=reader.provides(),
            dependencies=reader.dependencies(),
            extras=Extras.capture(raw, cls._KNOWN_KEYS),
        )

    def fingerprint_record(self) -> dict[str, object]:
        """Return every field that identifies this manifest, as JSON-serializable data."""
        return {
            "name": self.name,
            "version": self.version,
            "title": self.title,
            "description": self.description,
            "layout": asdict(self.layout),
            "provides": self.provides.to_json(),
            "dependencies": list(self.dependencies),
            "extras": self.extras.to_json(),
        }


@dataclass(frozen=True, slots=True)
class ManifestReader:
    """Reads typed fields from one decoded manifest mapping, labelling every diagnostic."""

    raw: Mapping[str, object]
    root: Path
    source: DiscoverySource
    label: str

    def name(self) -> PackageName:
        """Return the declared name, defaulting to the package directory name."""
        name = self.raw.get("name", self.root.name)
        if not isinstance(name, str) or not name.strip():
            raise PackageError(f"Package at '{self.root}' has an invalid name")
        return PackageName(name)

    def version(self) -> str | None:
        """Return the declared version, which must be a nonblank string when present."""
        version = self.optional_string("version")
        if version is not None and not version.strip():
            raise PackageError(f"{self.label} 'version' must not be blank")
        return version

    def optional_string(self, key: str) -> str | None:
        """Return ``raw[key]`` when it is a string, ``None`` when absent."""
        value = self.raw.get(key)
        if value is None:
            return None
        if not isinstance(value, str):
            hint = '; quote version values such as "1.10"' if key == "version" else ""
            raise PackageError(f"{self.label} '{key}' must be a string, got {value!r}{hint}")
        return value

    def layout(self) -> PackageLayout:
        """Return the ``layout`` block merged over the conventional defaults."""
        block = self.raw.get("layout", {})
        if not isinstance(block, dict):
            raise PackageError(f"{self.label} 'layout' must be a mapping")
        return PackageLayout.parse(block, label=self.label)

    def provides(self) -> PackageProvides:
        """Return the ``provides`` block, rejecting unknown keys and malformed lists."""
        block = self._block("provides", PackageProvides.KEYS)
        lists: dict[str, tuple[str, ...]] = {}
        for key in PackageProvides.KEYS:
            parsed = self._nonblank_strings(block.get(key, []))
            if parsed is None:
                raise PackageError(
                    f"{self.source.capitalize()} package 'provides.{key}' "
                    "must be a list of nonempty strings"
                )
            lists[key] = parsed
        return PackageProvides(**lists)

    def dependencies(self) -> tuple[PackageName, ...]:
        """Return the unique dependency names from ``dependencies.packages``."""
        block = self._block("dependencies", ("packages",))
        names = self._nonblank_strings(block.get("packages", []))
        if names is None or len(set(names)) != len(names):
            raise PackageError(
                f"{self.label} 'dependencies.packages' must be a list of unique nonempty "
                "package names"
            )
        return tuple(PackageName(name) for name in names)

    def _block(self, key: str, allowed: tuple[str, ...]) -> Mapping[str, object]:
        block = self.raw.get(key, {})
        if not isinstance(block, dict):
            raise PackageError(f"{self.label} '{key}' must be a mapping")
        unknown = sorted(str(item) for item in block if item not in allowed)
        if unknown:
            listing = ", ".join(allowed)
            expected = f" one of: {listing}" if len(allowed) > 1 else f": {listing}"
            raise PackageError(
                f"{self.label} has unknown {key} key {unknown[0]!r}; expected{expected}"
            )
        return block

    @staticmethod
    def _nonblank_strings(value: object) -> tuple[str, ...] | None:
        if not isinstance(value, list):
            return None
        if not all(isinstance(item, str) and item.strip() for item in value):
            return None
        return tuple(value)
