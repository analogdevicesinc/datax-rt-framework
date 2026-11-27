# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Identifier types shared by every registry module."""

from __future__ import annotations

from pathlib import Path
from typing import Literal, NewType

PackageName = NewType("PackageName", str)
PackageRoot = NewType("PackageRoot", Path)

DiscoverySource = Literal[
    "explicit", "environment", "workspace registry", "user registry", "workspace", "installed"
]
