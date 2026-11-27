# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Framework version detection from CMakeLists.txt."""

from __future__ import annotations

__all__ = ["FrameworkVersion", "detect_framework_version"]

import re
from dataclasses import dataclass
from pathlib import Path

_VERSION_RE = re.compile(r"project\([^)]*VERSION\s+(\d+)\.(\d+)\.(\d+)")


@dataclass(frozen=True, slots=True)
class FrameworkVersion:
    """Semantic version parsed from the framework's CMakeLists.txt."""

    major: int
    minor: int
    patch: int

    def __str__(self) -> str:
        return f"{self.major}.{self.minor}.{self.patch}"


def detect_framework_version(framework_root: Path) -> FrameworkVersion:
    """Extract the project VERSION from the framework's root CMakeLists.txt.

    Raises:
        FileNotFoundError: If framework_root or its CMakeLists.txt does not exist.
        ValueError: If the VERSION declaration cannot be parsed.
    """
    cmake_file = framework_root / "CMakeLists.txt"
    if not cmake_file.is_file():
        raise FileNotFoundError(f"Framework CMakeLists.txt not found: {cmake_file}")

    content = cmake_file.read_text()
    match = _VERSION_RE.search(content)
    if match is None:
        raise ValueError(f"Cannot extract project VERSION from {cmake_file}")

    return FrameworkVersion(
        major=int(match.group(1)),
        minor=int(match.group(2)),
        patch=int(match.group(3)),
    )
