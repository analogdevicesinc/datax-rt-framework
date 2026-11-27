# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Backend emitters: code generation, visualization, export."""

from __future__ import annotations

from typing import TYPE_CHECKING, Any

if TYPE_CHECKING:
    from .generate import generate_chain as generate_chain
    from .init import chain_init as chain_init
    from .renderer import TEMPLATES_DIR as TEMPLATES_DIR
    from .renderer import Renderer as Renderer

__all__ = ["TEMPLATES_DIR", "Renderer", "chain_init", "generate_chain"]


def __getattr__(name: str) -> Any:  # noqa: ANN401
    if name == "generate_chain":
        from .generate import generate_chain

        return generate_chain
    if name == "chain_init":
        from .init import chain_init

        return chain_init
    if name == "TEMPLATES_DIR":
        from .renderer import TEMPLATES_DIR

        return TEMPLATES_DIR
    if name == "Renderer":
        from .renderer import Renderer

        return Renderer
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")
