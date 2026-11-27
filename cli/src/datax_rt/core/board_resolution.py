# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Zephyr board resolution: the Zephyr board a resolved target builds for."""

from __future__ import annotations

from pathlib import Path
from typing import TYPE_CHECKING

from ._utils import match_subsystem
from .models import ToolchainConfig
from .target_resolution import read_soc_yaml
from .yaml import load_yaml
from .zephyr_board import ZephyrBoard

if TYPE_CHECKING:
    from .models import DXRTTarget
    from .yaml import YAMLLoader


def resolve_zephyr_board(
    dxrt_target: DXRTTarget,
    *,
    load_yaml: YAMLLoader = load_yaml,
) -> ZephyrBoard | None:
    """Return the Zephyr board *dxrt_target* builds for, or ``None`` if it has no Zephyr toolchain.

    The board is the target's board segment, so a board directory and the Zephyr board it builds
    for always share a name. The qualifiers default to ``[soc, subsystem]``; the subsystem's
    ``zephyr.qualifiers`` in ``soc.yaml`` overrides them.

    Raises:
        InvalidSocDescriptorError: The subsystem's ``toolchain`` or ``zephyr`` is malformed.
    """
    soc_yaml = Path(dxrt_target.soc_dir) / "soc.yaml"
    subsystems = read_soc_yaml(soc_yaml, load_yaml).get("subsystems", {}) or {}
    for key, entry in subsystems.items():
        if not (match_subsystem(key, dxrt_target.subsystem) and isinstance(entry, dict)):
            continue
        where = f"{soc_yaml}: subsystem {key!r}"
        if "zephyr" not in ToolchainConfig.parse_table(entry.get("toolchain"), where=where):
            return None
        qualifiers = ZephyrBoard.parse_qualifiers(entry, where=where)
        if qualifiers is None:
            qualifiers = (dxrt_target.soc, dxrt_target.subsystem)
        return ZephyrBoard(dxrt_target.board, qualifiers)
    return None
