# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

from typing import Any, Protocol

from datax_rt.schemas.v1.chain import SignalChainModel


class ChainValidationError(Exception):
    """One or more fatal validation errors in a signal chain."""

    def __init__(self, errors: list[str]) -> None:
        super().__init__("\n".join(errors))
        self.errors = errors


class ChainPass(Protocol):
    """Protocol for pipeline passes — transform or validate the full model."""

    def __call__(self, model: SignalChainModel, /, **ctx: Any) -> SignalChainModel:  # noqa: ANN401
        """Execute the pass against the full signal chain model."""
        ...
