# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""YAML validation and code generation for DataX-RT Framework."""

from importlib.metadata import PackageNotFoundError, version

try:
    __version__ = version("datax-rt")
except PackageNotFoundError:
    # Package metadata is unavailable when running from an uninstalled source tree.
    __version__ = "unknown"
