# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Host targets: POSIX builds named by CPU architecture rather than by board.

``DXRT_TARGET=host`` selects the build machine's architecture and ``host/<arch>`` a specific
one, such as ``host/aarch64`` for a Raspberry Pi. Each architecture is a SoC directory named
after it, so ``host/<arch>`` stands for the ``host/<arch>/<arch>`` board/SoC/subsystem triple.
"""

from __future__ import annotations

import platform
from types import MappingProxyType
from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from collections.abc import Mapping

HOST_FAMILY = "host"

# Operating systems report the same architecture under different names.
ARCH_ALIASES: Mapping[str, str] = MappingProxyType(
    {
        "amd64": "x86_64",
        "x64": "x86_64",
        "arm64": "aarch64",
    }
)


def normalize_arch(name: str) -> str:
    """Return the canonical architecture name for *name*, e.g. ``arm64`` -> ``aarch64``."""
    lowered = name.strip().lower()
    return ARCH_ALIASES.get(lowered, lowered)


def build_arch(machine: str | None = None) -> str:
    """Return the canonical architecture of the build machine.

    Args:
        machine: Machine name as reported by the OS; defaults to :func:`platform.machine`.
    """
    return normalize_arch(platform.machine() if machine is None else machine)
