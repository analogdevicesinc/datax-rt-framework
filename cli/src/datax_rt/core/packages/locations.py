# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Where registry files and environment package roots live for one process environment."""

from __future__ import annotations

import os
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import TYPE_CHECKING, ClassVar

if TYPE_CHECKING:
    from collections.abc import Mapping


@dataclass(frozen=True, slots=True)
class RegistryLocations:
    """Resolves registry paths from an injected environment and platform.

    The defaults describe the running process for registry paths. Tests and embedders pass their
    own *environ*, *platform* and *home* instead of patching globals.

    *environment_package_roots* is the environment tier of package discovery: package roots
    that are not listed in any registry. It is plain data, so a locations object either carries
    roots or does not. The constructor default is no roots; :meth:`from_environment` reads them
    from ``DATAX_RT_PACKAGE_PATH``, and ``dataclasses.replace`` swaps in explicit ones.
    """

    PACKAGE_PATH_VARIABLE: ClassVar[str] = "DATAX_RT_PACKAGE_PATH"
    WORKSPACE_VARIABLE: ClassVar[str] = "DATAX_RT_FRAMEWORK_WORKSPACE"
    WORKSPACE_MARKER: ClassVar[str] = "datax-rt-workspace.yaml"
    WORKSPACE_SEARCH_DEPTH: ClassVar[int] = 6

    environ: Mapping[str, str] = field(default_factory=lambda: os.environ)
    platform: str = field(default_factory=lambda: sys.platform)
    home: Path | None = None
    environment_package_roots: tuple[Path, ...] = ()

    @classmethod
    def from_environment(
        cls,
        environ: Mapping[str, str] = os.environ,
        *,
        platform: str = sys.platform,
        home: Path | None = None,
    ) -> RegistryLocations:
        """Describe *environ*, including the package roots listed in ``DATAX_RT_PACKAGE_PATH``."""
        raw = environ.get(cls.PACKAGE_PATH_VARIABLE, "")
        return cls(
            environ=environ,
            platform=platform,
            home=home,
            environment_package_roots=tuple(Path(item) for item in raw.split(os.pathsep) if item),
        )

    def user_registry(self, override: Path | None = None) -> Path:
        """Return the persistent user registry path, honoring an explicit *override*."""
        if override is not None:
            return override.expanduser()
        env_override = self.environ.get("DATAX_RT_PACKAGE_REGISTRY")
        if env_override:
            return Path(env_override).expanduser()
        return self._data_home() / "dataxrt" / "packages" / "registry.json"

    def workspace_registry(self, workspace_root: Path | None) -> Path | None:
        """Return the workspace registry path, if a workspace is available."""
        override = self.environ.get("DATAX_RT_WORKSPACE_PACKAGE_REGISTRY")
        if override:
            return Path(override).expanduser()
        if workspace_root is None:
            return None
        return workspace_root.expanduser() / ".dataxrt" / "packages.json"

    def workspace_root(self, explicit: Path | None, start: Path) -> Path | None:
        """Return the workspace root, or ``None`` when there is no active workspace.

        The order is an *explicit* root (what the caller resolved from a variable, cache entry or
        preset), then ``DATAX_RT_FRAMEWORK_WORKSPACE``, then the nearest directory at or above
        *start* that holds the workspace marker, looking at most
        :attr:`WORKSPACE_SEARCH_DEPTH` levels up. An empty variable counts as not given.
        """
        if explicit is not None:
            return explicit.expanduser()
        from_environment = self.environ.get(self.WORKSPACE_VARIABLE)
        if from_environment:
            return Path(from_environment).expanduser()
        for candidate in [start, *start.parents][: self.WORKSPACE_SEARCH_DEPTH]:
            if (candidate / self.WORKSPACE_MARKER).is_file():
                return candidate
        return None

    def _home(self) -> Path:
        return self.home if self.home is not None else Path.home()

    def _data_home(self) -> Path:
        if self.platform == "win32":
            return Path(self.environ.get("LOCALAPPDATA") or self._home() / "AppData" / "Local")
        if self.platform == "darwin":
            return self._home() / "Library" / "Application Support"
        return Path(self.environ.get("XDG_DATA_HOME") or self._home() / ".local" / "share")
