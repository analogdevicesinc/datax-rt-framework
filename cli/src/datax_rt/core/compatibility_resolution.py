# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Compatibility rule resolution from SOC directory YAML files."""

from __future__ import annotations

import re
from pathlib import Path
from typing import TYPE_CHECKING, Any

from ._utils import match_subsystem
from .models import CompatRules, DXRTTarget
from .yaml import load_yaml

if TYPE_CHECKING:
    from .yaml import YAMLLoader

_NAME = re.compile(r"(?:[a-z][a-z0-9_]*::)?[A-Za-z0-9_]+")


def _validate_name(name: str) -> None:
    if not _NAME.fullmatch(name):
        raise ValueError(
            f"invalid component name {name!r}: use [namespace::]name with alphanumeric "
            "and underscore only"
        )


def _load_subsystem_excluded(source: dict[str, Any], subsystem: str) -> set[str]:
    excluded: set[str] = set()
    subsystems = source.get("subsystems", {})
    if isinstance(subsystems, dict):
        for key, data in subsystems.items():
            if match_subsystem(key, subsystem) and isinstance(data, dict):
                raw = data.get("excluded", [])
                if isinstance(raw, list):
                    for name in raw:
                        if isinstance(name, str):
                            _validate_name(name)
                    excluded.update(raw)
    return excluded


def _layer_file(rules: CompatRules, path: Path, load_yaml: YAMLLoader) -> dict[str, Any]:
    """Merge *path* into *rules* (``excluded`` only when present); return its mapping."""
    data = load_yaml(path) if path.exists() else None
    if not isinstance(data, dict):
        return {}
    raw_excluded = data.get("excluded")
    if isinstance(raw_excluded, list):
        for name in raw_excluded:
            if isinstance(name, str):
                _validate_name(name)
        rules.excluded = list(raw_excluded)

    raw_restricted = data.get("restricted", {})
    if isinstance(raw_restricted, dict):
        for comp, allowed in raw_restricted.items():
            _validate_name(comp)
            if isinstance(allowed, list):
                rules.restricted[comp] = list(allowed)
    return data


def _load_family_rules(
    family_dir: Path,
    family: str,
    load_yaml: YAMLLoader,
    *,
    framework_target_root: Path | None = None,
) -> CompatRules:
    rules = CompatRules(family=family, excluded=[], has_rules=False, restricted={})
    paths = [family_dir / "compatibility.yaml"]
    if (
        framework_target_root is not None
        and isinstance(family, str)
        and family not in ("", "unknown")
        and Path(family).name == family  # a single directory name, no "../"
    ):
        paths.insert(0, framework_target_root / family / "compatibility.yaml")
    for path in paths:
        _layer_file(rules, path, load_yaml)
    rules.has_rules = bool(rules.excluded)
    return rules


def _apply_soc_overrides(
    base: CompatRules, soc_dir: Path, subsystem: str, load_yaml: YAMLLoader
) -> CompatRules:
    data = _layer_file(base, soc_dir / "compatibility.yaml", load_yaml)
    base.excluded = sorted(set(base.excluded).union(_load_subsystem_excluded(data, subsystem)))
    base.has_rules = bool(base.excluded)
    return base


def resolve_compatibility(
    dxrt_target: DXRTTarget,
    *,
    load_yaml: YAMLLoader = load_yaml,
    framework_target_root: Path | None = None,
) -> CompatRules:
    """Load compatibility rules from the resolved target's SOC directory hierarchy.

    Loads (in order):

    - ``soc_dir/soc.yaml``                — family name + per-subsystem exclusions
    - ``<framework_target_root>/<family>/compatibility.yaml`` — framework family rules,
      applied only to a SOC outside *framework_target_root* (in-tree SOCs are unchanged)
    - ``soc_dir/../compatibility.yaml``   — family-level excluded + restricted lists
    - ``soc_dir/compatibility.yaml``      — SOC-level excluded replacement,
                                             restricted overrides, and optional
                                             per-subsystem exclusions

    Args:
        dxrt_target: Resolved target carrying the SOC directory and subsystem name.
        load_yaml: YAML loader to read descriptors. Defaults to the stdlib-only
            minimal reader; pass a full parser to handle the complete YAML grammar.
        framework_target_root: ``lib/target`` of the framework; only a SoC outside
            it inherits the family rules found there.

    Returns:
        :class:`~datax_rt_core.models.CompatRules` populated from the files above.

    Raises:
        FileNotFoundError: If ``soc_dir/soc.yaml`` does not exist.
    """
    soc_dir = Path(dxrt_target.soc_dir)
    soc_file = soc_dir / "soc.yaml"
    if not soc_file.exists():
        raise FileNotFoundError(f"soc.yaml not found in: {soc_dir}")

    soc_data = load_yaml(soc_file)
    family: str = soc_data.get("family", "unknown")
    if framework_target_root is not None and soc_dir.resolve().is_relative_to(
        framework_target_root.resolve()
    ):
        framework_target_root = None
    rules = _load_family_rules(
        soc_dir.parent, family, load_yaml, framework_target_root=framework_target_root
    )
    rules = _apply_soc_overrides(rules, soc_dir, dxrt_target.subsystem, load_yaml)
    rules.excluded = sorted(
        set(rules.excluded).union(_load_subsystem_excluded(soc_data, dxrt_target.subsystem))
    )
    rules.has_rules = bool(rules.excluded)

    return rules
