# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from __future__ import annotations

from typing import Any, Protocol

from datax_rt.schemas.v1.component.model import ComponentModel


class ComponentPass(Protocol):
    """Protocol for component pipeline passes — transform or validate the full model."""

    def __call__(self, model: ComponentModel, /, *, ctx: dict[str, Any]) -> list[ComponentModel]:
        """Execute the pass against the full component model, returning a list of model(s)."""
        ...
