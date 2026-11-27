# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component loader and related utilities."""

from __future__ import annotations

import logging
from pathlib import Path
from typing import Any

from pydantic import ValidationError

from datax_rt.component.pipeline import run_pipeline
from datax_rt.component.registry import ComponentRegistry
from datax_rt.core.enums import VALID_COMPONENT_TYPES
from datax_rt.schemas.v1.component.model import ComponentModel
from datax_rt.settings import DXRTSettings, get_settings
from datax_rt.yaml import load_yaml

__all__ = ["load_component", "load_registry"]

logger = logging.getLogger(__name__)


def _is_module_candidate(path: Path) -> bool:
    """Return True if *path* is a YAML file with a recognised ``type`` field."""
    try:
        return load_yaml(path).get("type") in VALID_COMPONENT_TYPES
    except Exception:
        return False


def _find_module_descriptors(paths: list[Path]) -> list[Path]:
    """Recursively find module descriptor YAML files under *paths*.

    Raises:
        FileNotFoundError: If any entry in *paths* does not exist.
    """
    seen: dict[Path, None] = {}

    for path in paths:
        root = Path(path)
        if not root.exists():
            raise FileNotFoundError(f"Path does not exist: {root}")

        if root.is_file():
            seen.setdefault(root.resolve(), None)
        else:
            candidates = sorted(
                p
                for pattern in ("*.yaml", "*.yml")
                for p in root.rglob(pattern)
                if _is_module_candidate(p)
            )
            for yaml_file in candidates:
                seen.setdefault(yaml_file.resolve(), None)

    yaml_files = filter(lambda p: p.suffix in {".yaml", ".yml"}, seen.keys())
    return [f for f in yaml_files if f.is_file()]


def existing_paths(paths: list[Path]) -> list[Path]:
    """Return only existing paths, warning when optional paths are missing."""
    existing: list[Path] = []
    for path in paths:
        root = Path(path)
        if root.exists():
            existing.append(root)
        else:
            logger.warning("Skipping missing module search path: %s", root)
    return existing


def load_registry(
    paths: list[Path] | None = None,
    *,
    with_framework_modules: bool = True,
) -> ComponentRegistry:
    """Discover component YAML files and return a populated registry.

    Args:
        paths: Explicit paths to component files or directories.
        with_framework_modules: Whether to include framework module paths
            from DXRTSettings (DATAX_RT_FRAMEWORK_ROOT/lib/modules + DXRT_EXTRA_MODULES).
    """
    settings: DXRTSettings = get_settings()

    if with_framework_modules:
        explicit_paths = paths or []
        framework_paths = existing_paths(settings.module_descriptor_paths or [])
        input_paths = [*explicit_paths, *framework_paths]
    else:
        input_paths = list(paths or [])

    registry = ComponentRegistry()
    for yaml_path in _find_module_descriptors(input_paths):
        try:
            registry.load(yaml_path)
        except ValidationError as exc:
            logger.warning("Skipping '%s': invalid component schema\n%s", yaml_path, exc)

    return registry


def load_component(path: Path) -> list[ComponentModel]:
    """Parse, validate, and transform one component YAML file.

    Raises:
        pydantic.ValidationError: If schema validation fails.
        FileNotFoundError: If the path does not exist.
    """
    data = load_yaml(path)
    ctx: dict[str, Any] = {"source_path": path}
    model = ComponentModel.model_validate(data, context=ctx)

    return run_pipeline(model, ctx)
