# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Path handling shared by CLI discovery and dependency-free build resolution."""

from pathlib import Path


def dedupe_paths(paths: list[Path]) -> list[Path]:
    """Drop paths with the same resolved location, preserving order and first spelling.

    Paths need not exist. Resolution is used only for comparison; returned paths
    are the original objects, and the input list is not modified.
    """
    seen: set[Path] = set()
    unique: list[Path] = []
    for path in paths:
        key = path.resolve()
        if key not in seen:
            seen.add(key)
            unique.append(path)
    return unique
