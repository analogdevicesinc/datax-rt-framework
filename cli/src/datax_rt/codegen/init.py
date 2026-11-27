# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Renders a starter signal chain app template."""

from __future__ import annotations

from datax_rt.core.enums import Platform

__all__ = ["chain_init"]

from pathlib import Path

_TEMPLATE = "init/signal_chain.yaml.j2"


def chain_init(
    output_dir: Path,
    app_name: str,
    platform: Platform,
) -> None:
    """Render a starter signal_chain.yaml
    Raises:
        FileExistsError: if *output_dir* already exists.
    """
    if output_dir.exists():
        raise FileExistsError(f"Directory already exists: {output_dir}")

    from datax_rt.codegen.renderer import Renderer

    renderer = Renderer()
    content = renderer.render(
        _TEMPLATE,
        {"name": app_name, "platform": platform},
    )

    output_dir.mkdir(parents=True)
    (output_dir / "signal_chain.yaml").write_text(content)
