# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""The on-disk package registry: parsed document types and the file that stores them."""

from __future__ import annotations

import json
import os
import tempfile
from contextlib import suppress
from dataclasses import dataclass, field
from pathlib import Path
from stat import S_ISREG
from typing import ClassVar

from .errors import PackageError
from .extras import Extras
from .identifiers import PackageName, PackageRoot


@dataclass(frozen=True, slots=True)
class RegistryEntry:
    """One registered package checkout.

    ``extras`` holds keys written by other tool versions; they round-trip unchanged and
    are never interpreted by discovery.
    """

    name: PackageName
    root: PackageRoot
    version: str | None = None
    extras: Extras = field(default_factory=Extras)

    _KNOWN_KEYS: ClassVar[frozenset[str]] = frozenset({"name", "root", "version"})

    @classmethod
    def parse(cls, item: object, *, index: int, source: Path) -> RegistryEntry:
        """Validate one decoded ``packages`` item; *index* and *source* label diagnostics."""
        if not isinstance(item, dict):
            raise cls._malformed(item, index, source, "not a mapping")
        name, root, version = item.get("name"), item.get("root"), item.get("version")
        if not isinstance(name, str) or not name.strip():
            raise cls._malformed(item, index, source, "'name' must be a nonempty string")
        if not isinstance(root, str) or not root.strip():
            raise cls._malformed(item, index, source, "'root' must be a nonempty string")
        if version is not None and not isinstance(version, str):
            raise cls._malformed(item, index, source, "'version' must be a string or null")
        return cls(
            name=PackageName(name),
            root=PackageRoot(Path(root)),
            version=version,
            extras=Extras.capture(item, cls._KNOWN_KEYS),
        )

    def to_json(self) -> dict[str, object]:
        """Return the JSON object for this entry, including unknown extras."""
        return {
            **self.extras.to_json(),
            "name": self.name,
            "root": str(self.root),
            "version": self.version,
        }

    @staticmethod
    def _malformed(item: object, index: int, source: Path, reason: str) -> PackageError:
        return PackageError(
            f"Package registry '{source}' has a malformed entry at packages[{index}] "
            f"({reason}): {item!r}"
        )


@dataclass(frozen=True, slots=True)
class RegistryDocument:
    """Parsed registry file for schema version :attr:`SCHEMA_VERSION`."""

    entries: tuple[RegistryEntry, ...] = ()
    extras: Extras = field(default_factory=Extras)

    SCHEMA_VERSION: ClassVar[int] = 1
    _KNOWN_KEYS: ClassVar[frozenset[str]] = frozenset({"schema_version", "packages"})

    @classmethod
    def parse(cls, data: object, *, source: Path) -> RegistryDocument:
        """Validate decoded registry JSON; *source* only labels diagnostics.

        Raises:
            PackageError: The schema version is unsupported or a known field is malformed.
        """
        unsupported = PackageError(f"Unsupported package registry schema: {source}")
        if not isinstance(data, dict):
            raise unsupported
        version = data.get("schema_version")
        if isinstance(version, bool) or version != cls.SCHEMA_VERSION:
            raise unsupported
        packages = data.get("packages", [])
        if not isinstance(packages, list):
            raise PackageError(f"'packages' must be a list in package registry '{source}'")
        return cls(
            entries=tuple(
                RegistryEntry.parse(item, index=index, source=source)
                for index, item in enumerate(packages)
            ),
            extras=Extras.capture(data, cls._KNOWN_KEYS),
        )

    def to_json(self) -> dict[str, object]:
        """Return the JSON-serializable form, including unknown extras."""
        payload = self.extras.to_json()
        payload["schema_version"] = self.SCHEMA_VERSION
        payload["packages"] = [entry.to_json() for entry in self.entries]
        return payload


@dataclass(frozen=True, slots=True)
class RegistryFile:
    """A registry document stored at *path*."""

    path: Path

    def read(self) -> RegistryDocument:
        """Read the document, returning an empty one when the file does not exist."""
        target = self.path.expanduser()
        try:
            file_stat = target.stat()
        except FileNotFoundError:
            return RegistryDocument()
        except OSError as exc:
            raise PackageError(f"Cannot read package registry '{target}': {exc}") from exc
        if not S_ISREG(file_stat.st_mode):
            raise PackageError(f"Cannot read package registry '{target}': not a regular file")
        try:
            data = json.loads(target.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as exc:
            raise PackageError(f"Cannot read package registry '{target}': {exc}") from exc
        return RegistryDocument.parse(data, source=target)

    def write(self, document: RegistryDocument) -> Path:
        """Atomically write *document*, replacing any existing file; return the final path."""
        target = self.path.expanduser()
        target.parent.mkdir(parents=True, exist_ok=True)
        descriptor, temporary_name = tempfile.mkstemp(prefix=f".{target.name}.", dir=target.parent)
        temporary = Path(temporary_name)
        try:
            with os.fdopen(descriptor, "w", encoding="utf-8", newline="\n") as stream:
                json.dump(document.to_json(), stream, indent=2, sort_keys=True)
                stream.write("\n")
                stream.flush()
                os.fsync(stream.fileno())
            temporary.replace(target)
        except BaseException:
            with suppress(FileNotFoundError):
                temporary.unlink()
            raise
        return target
