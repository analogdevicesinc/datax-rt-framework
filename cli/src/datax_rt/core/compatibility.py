# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Unified component-target compatibility checking.

Single source of truth for the decision: "is component X compatible with
target Y?" — consumed by build resolution (CMake variable generation).

Component-declared constraints (arch, platform) are handled by CMake's
register_module() at build time, not here.
"""

from __future__ import annotations

__all__ = ["check_component_compat"]

from dataclasses import dataclass

from .models import CompatRules


@dataclass(slots=True)
class CompatVerdict:
    """Result of checking a single component against a target."""

    compatible: bool
    reason: str = ""


def _normalize_id(name: str) -> str:
    """Canonicalize a component identifier for rule matching.

    Component ids use hyphens (``gain-ndsp``) while compatibility.yaml rule
    keys are written with underscores (``gain_ndsp``); treat the two forms as
    equivalent so rules are not silently skipped.
    """
    return name.replace("-", "_")


def check_component_compat(
    component_id: str,
    target_subsystem_forms: set[str],
    rules: CompatRules,
) -> CompatVerdict:
    """Check whether a component is compatible with a target.

    Applies board/SoC compatibility layers:

    1. Excluded — component blacklisted for the entire SoC family
    2. Restricted — component allowed only on specific subsystems

    Component-level arch/platform constraints are enforced by CMake's
    register_module() at build time.

    Args:
        component_id: Registered component identifier.
        target_subsystem_forms: Set of subsystem identifiers — both bare
            (``"core0"``) and qualified (``"chip/core0"``) forms.
        rules: Compatibility rules resolved for the active SoC.

    Returns:
        :class:`CompatVerdict` with ``compatible=True`` if all checks pass,
        or ``compatible=False`` with a human-readable ``reason``.
    """
    normalized_id = _normalize_id(component_id)

    if rules.has_rules and normalized_id in {_normalize_id(e) for e in rules.excluded}:
        return CompatVerdict(
            compatible=False,
            reason=f"excluded from family '{rules.family}'",
        )

    restricted = {_normalize_id(comp): allowed for comp, allowed in rules.restricted.items()}
    if normalized_id in restricted:
        allowed = restricted[normalized_id]
        if not target_subsystem_forms & set(allowed):
            return CompatVerdict(
                compatible=False,
                reason=f"restricted to subsystems {allowed}",
            )

    return CompatVerdict(compatible=True)
