# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from collections.abc import Sequence
from dataclasses import dataclass, field
from pathlib import Path
from typing import ClassVar

from .errors import InvalidSocDescriptorError, InvalidTargetError
from .host import HOST_FAMILY, build_arch, normalize_arch
from .zephyr_board import ZephyrBoard

_TARGET_PART_COUNT = 3
DEFAULT_CMAKE_NAMESPACE = "dxrt"

# ---------------------------------------------------------------------------
# Target models
# ---------------------------------------------------------------------------


def parse_target_parts(target: str, *, build_machine: str | None = None) -> tuple[str, str, str]:
    """Extract ``board/soc/subsystem`` parts from a target string.

    ``host`` and ``host/<arch>`` stand for ``host/<arch>/<arch>``; bare ``host`` takes the
    architecture of the build machine.

    Args:
        target: ``board/soc/subsystem``, ``host`` or ``host/<arch>``.
        build_machine: Build machine name used for bare ``host``; defaults to the running one.

    Raises:
        InvalidTargetError: *target* has none of the accepted forms.
    """
    parts = target.strip("/").split("/")
    if parts[0] == HOST_FAMILY and len(parts) < _TARGET_PART_COUNT:
        arch = normalize_arch(parts[1]) if len(parts) > 1 else build_arch(build_machine)
        return HOST_FAMILY, arch, arch
    if len(parts) != _TARGET_PART_COUNT or not all(parts):
        raise InvalidTargetError(
            f"DXRT target must be 'host', 'host/<arch>' or 'board/soc/subsystem', got: {target!r}"
        )
    return parts[-3], parts[-2], parts[-1]


def format_target(board: str, soc: str, subsystem: str) -> str:
    """Return the canonical target string: ``host/<arch>`` for host targets."""
    if board == HOST_FAMILY and soc == subsystem:
        return f"{HOST_FAMILY}/{soc}"
    return f"{board}/{soc}/{subsystem}"


@dataclass(frozen=True, slots=True)
class DXRTTarget:
    """Resolved hardware target: geometry + filesystem paths derived from DXRT_TARGET.

    Constructed by :func:`~datax_rt.core.target_resolution.resolve_target`.
    """

    target: str
    arch: str
    family: str
    soc_dir: str  # path to soc directory containing soc.yaml
    board_dir: str  # soc_dir / board, or soc_dir for host targets

    @property
    def board(self) -> str:
        """Board segment extracted from ``target``."""
        return self._target_parts[0]

    @property
    def soc(self) -> str:
        """SoC segment extracted from ``target``."""
        return self._target_parts[1]

    @property
    def subsystem(self) -> str:
        """Subsystem segment extracted from ``target``."""
        return self._target_parts[2]

    @property
    def _target_parts(self) -> tuple[str, str, str]:
        return parse_target_parts(self.target)

    @property
    def subsystem_forms(self) -> set[str]:
        """Bare and qualified subsystem identifier forms for compatibility matching."""
        return {self.subsystem, f"{self.soc}/{self.subsystem}"}

    def as_cmake_vars(self) -> dict[str, str]:
        """Serialize target geometry and filesystem metadata as CMake variables."""
        return {
            "DXRT_TARGET": self.target,
            "DXRT_BOARD": self.board,
            "DXRT_SOC": self.soc,
            "DXRT_TARGET_SUBSYSTEM": self.subsystem,
            "DXRT_SOC_DIR": self.soc_dir,
            "DXRT_BOARD_DIR": self.board_dir,
            "DXRT_ARCH": self.arch,
        }


@dataclass(frozen=True, slots=True)
class ToolchainConfig:
    """Resolved toolchain metadata for a specific subsystem and platform."""

    variant: str = ""
    env: tuple[str, ...] = ()
    triplet: str = ""  # GNU triplet whose prefixed compilers cross-build for the target

    DEFAULT_KEY: ClassVar[str] = "default"

    @classmethod
    def parse_table(cls, value: object, *, where: str) -> dict[str, ToolchainConfig]:
        """Parse a subsystem's ``toolchain`` value into entries keyed by platform.

        Accepts a mapping of platform to a variant string or a ``{variant, env}`` mapping, a
        list whose first item is the variant for every platform (key ``default``), or nothing.

        Raises:
            InvalidSocDescriptorError: *value* has any other shape; *where* names the subsystem.
        """
        if value is None:
            return {}
        if isinstance(value, list):
            if not all(isinstance(item, str) for item in value):
                raise InvalidSocDescriptorError(f"{where}: 'toolchain' list must hold strings")
            return {cls.DEFAULT_KEY: cls(variant=value[0])} if value else {}
        if not isinstance(value, dict):
            raise InvalidSocDescriptorError(
                f"{where}: 'toolchain' must be a mapping of platform to toolchain or a list"
            )
        return {
            str(platform): cls.parse(entry, where=f"{where}: toolchain for {platform!r}")
            for platform, entry in value.items()
            if entry not in (None, "", {})
        }

    @classmethod
    def parse(cls, entry: object, *, where: str) -> ToolchainConfig:
        """Parse one platform entry: a variant string or a ``{variant, env, triplet}`` mapping.

        Raises:
            InvalidSocDescriptorError: *entry* has any other shape; *where* names its location.
        """
        if isinstance(entry, str):
            return cls(variant=entry)
        if not isinstance(entry, dict):
            raise InvalidSocDescriptorError(f"{where} must be a string or a mapping")
        variant = entry.get("variant") or ""
        env = entry.get("env") or []
        triplet = entry.get("triplet")
        if triplet is None:
            triplet = ""
        if not isinstance(variant, str):
            raise InvalidSocDescriptorError(f"{where}: 'variant' must be a string")
        if not isinstance(env, list) or not all(isinstance(item, str) for item in env):
            raise InvalidSocDescriptorError(f"{where}: 'env' must be a list of strings")
        if not isinstance(triplet, str):
            raise InvalidSocDescriptorError(f"{where}: 'triplet' must be a string")
        return cls(variant=variant, env=tuple(env), triplet=triplet)

    def as_cmake_defaults(self) -> dict[str, str]:
        """Serialize toolchain metadata as CMake variables that a consumer may override."""
        return {
            "DXRT_TOOLCHAIN_VARIANT": self.variant,
            "DXRT_TOOLCHAIN_ENV_REQUIRED": _cmake_list(self.env),
        }


# ---------------------------------------------------------------------------
# Compatibility models
# ---------------------------------------------------------------------------


@dataclass(slots=True)
class CompatRules:
    """Compatibility rules loaded from SOC and family YAML files."""

    family: str = ""
    excluded: list[str] = field(default_factory=list)
    has_rules: bool = False
    restricted: dict[str, list[str]] = field(default_factory=dict)

    def as_cmake_vars(self) -> dict[str, str]:
        """Serialize compatibility metadata as CMake variables."""
        cmake_vars = {
            "DXRT_COMPAT_FAMILY": self.family,
            "DXRT_COMPAT_EXCLUDED": _cmake_list(self.excluded),
            "DXRT_COMPAT_HAS_RULES": "TRUE" if self.has_rules else "FALSE",
            "DXRT_COMPAT_RESTRICTED": _cmake_list(list(self.restricted.keys())),
        }
        for comp, allowed in self.restricted.items():
            cmake_vars[f"DXRT_COMPAT_RESTRICTED_{comp}"] = _cmake_list(allowed)
        return cmake_vars


# ---------------------------------------------------------------------------
# Component models
# ---------------------------------------------------------------------------


@dataclass(slots=True)
class ComponentEntry:
    """A discovered component/module entry parsed from a YAML descriptor."""

    id: str
    type: str = ""
    description: str = ""
    yaml_path: Path = field(default_factory=Path)


@dataclass(frozen=True, slots=True)
class CMakeModuleRegistration:
    """One ``register_module()`` invocation discovered in a CMakeLists.txt file."""

    name: str
    cmake_path: Path
    requires_platform: tuple[str, ...] = ()
    compatibility_arch: tuple[str, ...] = ()
    namespace: str = DEFAULT_CMAKE_NAMESPACE

    @property
    def module_id(self) -> str:
        """Bare name for the default namespace, ``<namespace>::<name>`` otherwise."""
        if self.namespace == DEFAULT_CMAKE_NAMESPACE:
            return self.name
        return f"{self.namespace}::{self.name}"


@dataclass(frozen=True, slots=True)
class ResolvedBuildConfiguration:
    """Resolved build inputs and metadata for downstream consumers."""

    target: DXRTTarget
    compat: CompatRules
    toolchain: ToolchainConfig
    build_arch: str
    toolchain_prefix: str = ""  # optional default prefix, not the application's compiler choice
    package_paths: list[Path] = field(default_factory=list)
    package_module_roots: list[Path] = field(default_factory=list)
    resolved_package_ids: list[str] = field(default_factory=list)
    zephyr_module_roots: list[Path] = field(default_factory=list)
    zephyr_board: ZephyrBoard | None = None

    def as_cmake_defaults(self) -> dict[str, str]:
        """Serialize the values CMake applies only if the consumer has not set them."""
        return self.toolchain.as_cmake_defaults()

    def as_cmake_vars(self) -> dict[str, str]:
        """Serialize the resolved build configuration as CMake variables that CMake always sets."""
        cmake_vars: dict[str, str] = {}
        cmake_vars.update(self.target.as_cmake_vars())
        cmake_vars["DXRT_BUILD_ARCH"] = self.build_arch
        cmake_vars["DXRT_TOOLCHAIN_PREFIX"] = self.toolchain_prefix
        cmake_vars.update(self.compat.as_cmake_vars())
        cmake_vars["DXRT_PACKAGE_PATHS"] = _cmake_list(self.package_paths)
        cmake_vars["DXRT_RESOLVED_PACKAGE_IDS"] = _cmake_list(self.resolved_package_ids)
        cmake_vars["DXRT_RESOLVED_ZEPHYR_MODULE_ROOTS"] = _cmake_list(self.zephyr_module_roots)
        board = self.zephyr_board
        cmake_vars["DXRT_ZEPHYR_BOARD"] = board.board if board else ""
        cmake_vars["DXRT_ZEPHYR_BOARD_QUALIFIERS"] = _cmake_list(board.qualifiers if board else ())
        cmake_vars["DXRT_ZEPHYR_BOARD_TARGET"] = board.target if board else ""
        return cmake_vars


def _cmake_list(items: Sequence[object]) -> str:
    """Join items into a CMake semicolon-separated list string.

    A semicolon inside an item is escaped with a backslash so CMake keeps it as one element.
    """
    return ";".join(str(item).replace(";", "\\;") for item in items)
