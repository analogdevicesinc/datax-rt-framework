# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""YAML loading utilities."""

from __future__ import annotations

__all__ = ["load_yaml"]

from typing import TYPE_CHECKING, Any

from ruamel.yaml import YAML

if TYPE_CHECKING:
    from pathlib import Path


def load_yaml(path: Path) -> Any:  # noqa: ANN401
    """Load a YAML file and return its contents."""
    return YAML().load(path)
