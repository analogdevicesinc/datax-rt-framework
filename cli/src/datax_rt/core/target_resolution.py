# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Target resolution: resolve a target string into filesystem paths and metadata."""

from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING, Any

from ._utils import match_subsystem
from .errors import (
    AmbiguousProviderError,
    InvalidSocDescriptorError,
    SocDescriptorNotFoundError,
    TargetNotFoundError,
)
from .host import HOST_FAMILY, build_arch
from .models import DXRTTarget, ToolchainConfig, format_target, parse_target_parts
from .yaml import load_yaml
from .zephyr_board import ZephyrBoard

if TYPE_CHECKING:
    from .yaml import YAMLLoader

# A parsed soc.yaml is untyped until validated.
type SocDocument = Any


def resolve_target(
    target: str,
    target_roots: list[Path],
    *,
    load_yaml: YAMLLoader = load_yaml,
    build_machine: str | None = None,
) -> DXRTTarget:
    """Resolve a ``board/soc/subsystem``, ``host`` or ``host/<arch>`` target string.

    Host targets resolve to the canonical ``host/<arch>`` form and have no board directory
    below their SoC directory.

    Args:
        target: Target string, see :func:`~datax_rt.core.models.parse_target_parts`.
        target_roots: Directories to search for the matching ``soc.yaml``.
        load_yaml: YAML loader to read descriptors. Defaults to the stdlib-only
            minimal reader; pass a full parser (e.g. ``datax_rt.yaml.load_yaml``)
            to handle the complete YAML grammar.
        build_machine: Build machine name used for bare ``host``; defaults to the running one.
    """
    board, soc, subsystem = parse_target_parts(target, build_machine=build_machine)

    soc_dir = _resolve_soc_dir(soc, target_roots)
    soc_yaml = soc_dir / "soc.yaml"

    return DXRTTarget(
        target=format_target(board, soc, subsystem),
        arch=_resolve_arch(soc_yaml, subsystem, load_yaml),
        family=_resolve_family(soc_yaml, load_yaml),
        soc_dir=str(soc_dir),
        board_dir=str(soc_dir if board == HOST_FAMILY else soc_dir / board),
    )


def validate_soc_descriptor(
    soc_yaml: Path,
    subsystem: str,
    *,
    load_yaml: YAMLLoader = load_yaml,
) -> None:
    """Validate that *soc_yaml* declares the required shape for *subsystem*.

    Unlike :func:`resolve_target`/``_resolve_arch`` (which degrade gracefully so a
    scoped, best-effort lookup never fails), this raises on the first problem found
    so a malformed descriptor fails loudly during a real build. Call this only from
    the full resolver pipeline, never from a best-effort lookup.

    Raises:
        SocDescriptorNotFoundError: If *soc_yaml* does not exist.
        InvalidSocDescriptorError: If *soc_yaml* cannot be read, its document root is not a
            mapping, ``family`` is missing, it declares ``boards`` (boards live in
            ``<soc_dir>/<board>/board.yaml``), ``subsystems`` is missing or malformed, no entry
            matches *subsystem*, that entry has a missing or non-string ``arch``, its
            ``toolchain``, ``link`` or ``zephyr`` has the wrong shape, or it sets ``zephyr``
            without a ``zephyr`` toolchain.
    """
    if not soc_yaml.exists():
        raise SocDescriptorNotFoundError(f"soc.yaml not found: {soc_yaml}")

    data = read_soc_yaml(soc_yaml, load_yaml)
    if not isinstance(data, dict):
        raise InvalidSocDescriptorError(f"{soc_yaml}: document root must be a mapping")

    family = data.get("family")
    if not isinstance(family, str) or not family:
        raise InvalidSocDescriptorError(
            f"{soc_yaml}: 'family' is required and must be a non-empty string"
        )

    if "boards" in data:
        raise InvalidSocDescriptorError(
            f"{soc_yaml}: 'boards' is not supported; declare each board in its own "
            "'<soc_dir>/<board>/board.yaml'"
        )

    subsystems = data.get("subsystems")
    if not isinstance(subsystems, dict) or not subsystems:
        raise InvalidSocDescriptorError(
            f"{soc_yaml}: 'subsystems' is required and must be a non-empty mapping"
        )

    for key, sub_data in subsystems.items():
        if match_subsystem(key, subsystem):
            _validate_subsystem_entry(sub_data, where=f"{soc_yaml}: subsystem {key!r}")
            return

    raise InvalidSocDescriptorError(
        f"{soc_yaml}: no subsystem matching {subsystem!r} found in 'subsystems'"
    )


def _validate_subsystem_entry(sub_data: object, *, where: str) -> None:
    """Validate one ``subsystems`` entry of a ``soc.yaml``; *where* names it in diagnostics."""
    if not isinstance(sub_data, dict):
        raise InvalidSocDescriptorError(f"{where} must be a mapping")
    arch = sub_data.get("arch")
    if not isinstance(arch, str) or not arch:
        raise InvalidSocDescriptorError(f"{where} is missing a non-empty string 'arch'")
    toolchains = ToolchainConfig.parse_table(sub_data.get("toolchain"), where=where)
    qualifiers = ZephyrBoard.parse_qualifiers(sub_data, where=where)
    if qualifiers is not None and "zephyr" not in toolchains:
        raise InvalidSocDescriptorError(
            f"{where}: 'zephyr' is set but the subsystem has no 'zephyr' toolchain"
        )
    link = sub_data.get("link")
    if link is not None and not (
        isinstance(link, dict)
        and all(isinstance(link.get(name, ""), str) for name in ("class-name", "header"))
    ):
        raise InvalidSocDescriptorError(
            f"{where}: 'link' must be a mapping with string 'class-name' and 'header'"
        )


def resolve_toolchain(
    dxrt_target: DXRTTarget,
    platform: str,
    *,
    load_yaml: YAMLLoader = load_yaml,
) -> ToolchainConfig:
    """Resolve toolchain variant and env vars for a resolved target and platform.

    Args:
        dxrt_target: A resolved :class:`DXRTTarget`.
        platform: Platform key (e.g. ``"zephyr"``).
        load_yaml: YAML loader to read ``soc.yaml`` (defaults to the minimal reader).

    Raises:
        SocDescriptorNotFoundError: If soc.yaml does not exist.
        InvalidSocDescriptorError: If soc.yaml cannot be read or ``subsystems`` is not a mapping.
    """
    soc_yaml = Path(dxrt_target.soc_dir) / "soc.yaml"
    if not soc_yaml.exists():
        raise SocDescriptorNotFoundError(f"soc.yaml not found: {soc_yaml}")

    data = read_soc_yaml(soc_yaml, load_yaml)
    subsystems = data.get("subsystems", {}) or {}
    if not isinstance(subsystems, dict):
        raise InvalidSocDescriptorError(f"'subsystems' in {soc_yaml} must be a mapping")

    for key, sub_data in subsystems.items():
        if not (match_subsystem(key, dxrt_target.subsystem) and isinstance(sub_data, dict)):
            continue
        table = ToolchainConfig.parse_table(
            sub_data.get("toolchain"), where=f"{soc_yaml}: subsystem {key!r}"
        )
        return table.get(platform) or table.get(ToolchainConfig.DEFAULT_KEY) or ToolchainConfig()

    return ToolchainConfig()


def resolve_toolchain_prefix(
    dxrt_target: DXRTTarget,
    toolchain: ToolchainConfig,
    *,
    build_machine: str | None = None,
) -> str:
    """Return the default cross-compiler prefix, or ``""`` if no prefix is needed or declared.

    A target whose toolchain declares a ``triplet`` is cross-built from any other architecture.
    An absent default triplet does not prevent an application from supplying its own toolchain.
    Consumers selecting the default must check the build and target architectures separately.

    Args:
        dxrt_target: A resolved :class:`DXRTTarget`.
        toolchain: Its toolchain for the selected platform.
        build_machine: Build machine name; defaults to the running one.
    """
    if dxrt_target.arch == build_arch(build_machine):
        return ""
    if toolchain.triplet:
        return f"{toolchain.triplet}-"
    return ""


def read_soc_yaml(soc_yaml: Path, load_yaml: YAMLLoader) -> SocDocument:
    """Load *soc_yaml*, reporting an unreadable or undecodable file as a descriptor error."""
    try:
        return load_yaml(soc_yaml)
    except (OSError, UnicodeDecodeError) as exc:
        raise InvalidSocDescriptorError(f"{soc_yaml}: cannot be read: {exc}") from exc


def _resolve_arch(soc_yaml: Path, subsystem: str, load_yaml: YAMLLoader) -> str:
    """Extract arch for a subsystem from soc.yaml."""
    if not soc_yaml.exists():
        return ""
    data = read_soc_yaml(soc_yaml, load_yaml)
    if not isinstance(data, dict):
        return ""
    subsystems = data.get("subsystems", {}) or {}
    if not isinstance(subsystems, dict):
        return ""
    for key, sub_data in subsystems.items():
        if match_subsystem(key, subsystem) and isinstance(sub_data, dict):
            return sub_data.get("arch", "")
    return ""


def _resolve_family(soc_yaml: Path, load_yaml: YAMLLoader) -> str:
    """Extract family from soc.yaml."""
    if not soc_yaml.exists():
        return ""
    data = read_soc_yaml(soc_yaml, load_yaml)
    if not isinstance(data, dict):
        return ""
    family = data.get("family", "")
    if isinstance(family, str):
        return family
    return ""


def _resolve_soc_dir(soc: str, roots: list[Path]) -> Path:
    """Locate the directory containing ``soc.yaml`` for the given *soc* name.

    Searches every root (rather than stopping at the first match) so that two
    providers of the same SoC name are both found: there is no documented
    precedence between them, so this reports the ambiguity instead of silently
    picking whichever provider happened to be searched first.

    Raises:
        TargetNotFoundError: If no matching directory is found under any of *roots*.
        AmbiguousProviderError: If more than one directory named *soc* is found.
    """
    matches: list[Path] = []
    seen: set[Path] = set()
    for root_str in roots:
        root = Path(root_str)
        if not root.is_dir():
            continue
        for soc_yaml in root.rglob("soc.yaml"):
            if soc_yaml.parent.name != soc:
                continue
            resolved = soc_yaml.parent.resolve()
            if resolved not in seen:
                seen.add(resolved)
                matches.append(soc_yaml.parent)

    if not matches:
        raise TargetNotFoundError(
            f"No soc directory named '{soc}' found under: " + ", ".join(str(r) for r in roots)
        )
    if len(matches) > 1:
        names = ", ".join(str(match) for match in matches)
        raise AmbiguousProviderError(f"SoC '{soc}' is provided by multiple directories: {names}")
    return matches[0]
