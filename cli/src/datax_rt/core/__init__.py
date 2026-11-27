# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Dependency-light DataX-RT package discovery and build resolution core."""

from __future__ import annotations

from .board import Board, list_boards, load_board, validate_board
from .build_resolution import resolve_build_configuration
from .enums import ComponentRole, ComponentType, DType, LogLevel, Platform, TargetRole
from .errors import (
    AmbiguousProviderError,
    BoardNotFoundError,
    BuildResolutionError,
    FrameworkRootNotFoundError,
    InvalidBoardDescriptorError,
    InvalidPlatformError,
    InvalidSocDescriptorError,
    InvalidTargetError,
    SocDescriptorNotFoundError,
    TargetNotFoundError,
    UnknownPackageError,
)
from .models import DXRTTarget
from .paths import dedupe_paths
from .version import FrameworkVersion, detect_framework_version
from .zephyr_board import ZephyrBoard

__all__ = [
    "AmbiguousProviderError",
    "Board",
    "BoardNotFoundError",
    "BuildResolutionError",
    "ComponentRole",
    "ComponentType",
    "DType",
    "DXRTTarget",
    "FrameworkRootNotFoundError",
    "FrameworkVersion",
    "InvalidBoardDescriptorError",
    "InvalidPlatformError",
    "InvalidSocDescriptorError",
    "InvalidTargetError",
    "LogLevel",
    "Platform",
    "SocDescriptorNotFoundError",
    "TargetNotFoundError",
    "TargetRole",
    "UnknownPackageError",
    "ZephyrBoard",
    "dedupe_paths",
    "detect_framework_version",
    "list_boards",
    "load_board",
    "resolve_build_configuration",
    "validate_board",
]
