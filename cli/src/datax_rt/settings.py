# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Datax-RT settings."""

from __future__ import annotations

__all__ = ["DXRTSettings", "get_settings"]


import os
from functools import cached_property
from pathlib import Path
from typing import NamedTuple

from pydantic import Field, field_validator
from pydantic_settings import BaseSettings, SettingsConfigDict

from datax_rt.core import dedupe_paths
from datax_rt.utils import split_to_list

from .core.enums import LogLevel, Platform
from .core.packages import DiscoveryInputs, PackageDiscovery, RegistryLocations


class EnvironmentPackageDirs(NamedTuple):
    """Module and target directories of the packages on ``DATAX_RT_PACKAGE_PATH``."""

    modules: list[Path]
    targets: list[Path]


class DXRTSettings(BaseSettings):
    """Environment-based configuration."""

    model_config = SettingsConfigDict(
        case_sensitive=True,
        env_ignore_empty=True,
        extra="ignore",
    )

    DATAX_RT_FRAMEWORK_ROOT: Path | None = Field(default=None)
    """Root of the framework installation."""

    DATAX_RT_FRAMEWORK_WORKSPACE: Path | None = Field(default=None)
    """Root of the framework workspace."""

    DXRT_EXTRA_MODULES: list[Path] | None = Field(default=None)
    """Colon-separated additional modules directories."""

    DXRT_EXTRA_TARGETS: list[Path] | None = Field(default=None)
    """Colon-separated additional target descriptor directories."""

    DXRT_LOG_LEVEL: LogLevel = Field(default=LogLevel.ERR)
    """Python tool CLI verbosity (controls logging output of the datax-rt tool)."""

    DXRT_PLATFORM: Platform | None = Field(default=None)
    """Target platform for build and resolution logic."""

    @field_validator("DXRT_EXTRA_MODULES", "DXRT_EXTRA_TARGETS", mode="before")
    @classmethod
    def split_paths(cls, v: str | list[Path] | None) -> list[Path] | None:
        """Accept ``PATH:PATH`` strings from the environment."""
        return split_to_list(v)

    # derived properties
    @property
    def framework_modules_dir(self) -> Path | None:
        """``$DATAX_RT_FRAMEWORK_ROOT/lib/modules``, or ``None``."""
        if self.DATAX_RT_FRAMEWORK_ROOT is None:
            return None
        return self.DATAX_RT_FRAMEWORK_ROOT / "lib" / "modules"

    @property
    def module_descriptor_paths(self) -> list[Path]:
        """Ordered list of directories to search for module files."""
        paths: list[Path] = []
        if self.framework_modules_dir is not None:
            paths.append(self.framework_modules_dir)
        paths.extend(self.framework_package_modules_dirs)
        if self.framework_targets_dir is not None:
            paths.append(self.framework_targets_dir)
        paths.extend(self.framework_package_targets_dirs)
        env = self.environment_package_dirs
        paths.extend(env.modules)
        # Mirrors ``<framework>/packages/*/targets``, which also hold module descriptors.
        paths.extend(env.targets)
        if self.DXRT_EXTRA_MODULES:
            paths.extend(self.DXRT_EXTRA_MODULES)
        return dedupe_paths(paths)

    @property
    def module_roots(self) -> list[Path]:
        """Ordered CMake module roots; unlike descriptor paths, these exclude ``targets/`` dirs."""
        roots: list[Path] = []
        if self.framework_modules_dir is not None:
            roots.append(self.framework_modules_dir)
        roots.extend(self.framework_package_modules_dirs)
        roots.extend(self.environment_package_dirs.modules)
        if self.DXRT_EXTRA_MODULES:
            roots.extend(self.DXRT_EXTRA_MODULES)
        return dedupe_paths(roots)

    @cached_property
    def environment_package_dirs(self) -> EnvironmentPackageDirs:
        """Module and target dirs of the packages on ``DATAX_RT_PACKAGE_PATH``."""
        if not os.environ.get("DATAX_RT_PACKAGE_PATH"):
            return EnvironmentPackageDirs([], [])

        packages = PackageDiscovery(
            DiscoveryInputs(include_persistent=False, include_workspace_packages=False),
            RegistryLocations.from_environment(),
        ).discover()
        modules = [p.modules_dir for p in packages if p.modules_dir is not None]
        targets = [p.targets_dir for p in packages if p.targets_dir is not None]
        return EnvironmentPackageDirs(modules, targets)

    @property
    def framework_targets_dir(self) -> Path | None:
        """``$DATAX_RT_FRAMEWORK_ROOT/lib/target``, or ``None``."""
        if self.DATAX_RT_FRAMEWORK_ROOT is None:
            return None
        return self.DATAX_RT_FRAMEWORK_ROOT / "lib" / "target"

    @property
    def framework_package_modules_dirs(self) -> list[Path]:
        """Each ``$DATAX_RT_FRAMEWORK_ROOT/packages/<package>/modules`` that exists."""
        return self._framework_package_dirs("modules")

    @property
    def framework_package_targets_dirs(self) -> list[Path]:
        """Each ``$DATAX_RT_FRAMEWORK_ROOT/packages/<package>/targets`` that exists."""
        return self._framework_package_dirs("targets")

    @property
    def target_descriptor_roots(self) -> list[Path]:
        """Directories holding ``soc.yaml`` files and target board files."""
        roots = [self.framework_targets_dir] if self.framework_targets_dir is not None else []
        roots.extend(self.framework_package_targets_dirs)
        roots.extend(self.environment_package_dirs.targets)
        if self.DXRT_EXTRA_TARGETS:
            roots.extend(self.DXRT_EXTRA_TARGETS)
        return dedupe_paths(roots)

    def _framework_package_dirs(self, name: str) -> list[Path]:
        """Existing ``packages/*/<name>`` directories under the framework root, sorted."""
        if self.DATAX_RT_FRAMEWORK_ROOT is None:
            return []
        packages_dir = self.DATAX_RT_FRAMEWORK_ROOT / "packages"
        return sorted(path for path in packages_dir.glob(f"*/{name}") if path.is_dir())

    @property
    def workspace_apps_dir(self) -> Path | None:
        """``$DATAX_RT_FRAMEWORK_WORKSPACE/apps``, or ``None``."""
        if self.DATAX_RT_FRAMEWORK_WORKSPACE is None:
            return None
        return self.DATAX_RT_FRAMEWORK_WORKSPACE / "apps"


_settings: DXRTSettings | None = None


def get_settings() -> DXRTSettings:
    """Return the cached DXRTSettings instance."""
    global _settings  # noqa: PLW0603
    if _settings is None:
        _settings = DXRTSettings()
    return _settings
