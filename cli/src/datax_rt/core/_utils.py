# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Private utilities shared across domain slices. Not part of the public API."""

from __future__ import annotations


def match_subsystem(key: str, subsystem: str) -> bool:
    """Return True if *key* matches *subsystem* literally or as a ``soc/subsystem`` suffix."""
    return key == subsystem or key.rsplit("/", maxsplit=1)[-1] == subsystem
