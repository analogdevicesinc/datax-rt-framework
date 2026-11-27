# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from pathlib import Path


def split_to_list(v: str | list[Path] | None, separator: str = ":") -> list[Path] | None:
    """Split a separated string into a list of ``Path`` objects."""
    if v is None or isinstance(v, list):
        return v
    raw = str(v).strip()
    if not raw:
        return None
    return [Path(p) for p in raw.split(separator) if p]
