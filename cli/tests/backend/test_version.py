# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for datax_rt.core.version — framework version detection."""

from __future__ import annotations

from pathlib import Path

import pytest

from datax_rt.core.version import FrameworkVersion, detect_framework_version


def test_detect_from_valid_cmake(tmp_path: Path) -> None:
    cmake = tmp_path / "CMakeLists.txt"
    cmake.write_text(
        "cmake_minimum_required(VERSION 3.25)\n"
        "project(datax_rt_framework\n"
        "    VERSION 2.3.1\n"
        "    LANGUAGES C CXX\n"
        ")\n"
    )
    v = detect_framework_version(tmp_path)
    assert v == FrameworkVersion(major=2, minor=3, patch=1)
    assert str(v) == "2.3.1"


def test_detect_single_line_project(tmp_path: Path) -> None:
    cmake = tmp_path / "CMakeLists.txt"
    cmake.write_text("project(myfw VERSION 1.0.0 LANGUAGES C)\n")
    v = detect_framework_version(tmp_path)
    assert v == FrameworkVersion(major=1, minor=0, patch=0)


def test_missing_cmake_file(tmp_path: Path) -> None:
    with pytest.raises(FileNotFoundError):
        detect_framework_version(tmp_path)


def test_no_version_in_cmake(tmp_path: Path) -> None:
    cmake = tmp_path / "CMakeLists.txt"
    cmake.write_text("project(myfw LANGUAGES C)\n")
    with pytest.raises(ValueError, match="Cannot extract"):
        detect_framework_version(tmp_path)
