# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Domain enums for datax-rt component and signal chain models."""

from __future__ import annotations

from dataclasses import dataclass
from enum import IntEnum, StrEnum


class ComponentType(StrEnum):
    """Component kind."""

    NODE = "node"
    PORT = "port"
    LINK = "link"


VALID_COMPONENT_TYPES: frozenset[str] = frozenset(t.value for t in ComponentType)


class ComponentRole(StrEnum):
    """Topological position of a node in the signal chain."""

    SOURCE = "source"
    PROCESS = "process"
    SINK = "sink"
    ANY = "any"


class TargetRole(StrEnum):
    """Execution role of a target in the signal chain."""

    PARENT = "parent"
    CHILD = "child"


class DType(StrEnum):
    """Signal data type for component data interfaces and dataflow validation."""

    FLOAT = "float"
    DOUBLE = "double"
    INT8 = "int8_t"
    INT16 = "int16_t"
    INT32 = "int32_t"
    INT64 = "int64_t"
    UINT8 = "uint8_t"
    UINT16 = "uint16_t"
    UINT32 = "uint32_t"
    UINT64 = "uint64_t"

    def is_compatible_with(self, accepted: list[str]) -> bool:
        """Return True if this dtype is compatible with any of the accepted dtype strings."""
        if self.value in accepted or self in accepted:
            return True
        return any(
            frozenset({self, DType(a)}) in _DTYPE_COMPATIBLE_PAIRS
            for a in accepted
            if a in DType._value2member_map_
        )


_DTYPE_COMPATIBLE_PAIRS: frozenset[frozenset[DType]] = frozenset(
    {
        frozenset({DType.FLOAT, DType.DOUBLE}),
        frozenset({DType.INT8, DType.UINT8}),
        frozenset({DType.INT16, DType.UINT16}),
        frozenset({DType.INT32, DType.UINT32}),
        frozenset({DType.INT64, DType.UINT64}),
    }
)


class Platform(StrEnum):
    """Build platform identifier used in BuildConfig and PlatformBuildSpec."""

    ZEPHYR = "zephyr"
    BM = "bm"
    POSIX = "posix"
    NOOS = "noos"


VALID_PLATFORMS: tuple[str, ...] = tuple(p.value for p in Platform)


class LogLevel(IntEnum):
    """Log level verbosity for build and runtime diagnostics.  Higher is more verbose."""

    NONE = 0
    ERR = 1
    WRN = 2
    INF = 3
    DBG = 4
