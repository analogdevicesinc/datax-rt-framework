# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Signal chain YAML loading and processing entry points."""

from __future__ import annotations

__all__ = ["ChainPass", "load_signal_chain", "run_pipeline"]

from pathlib import Path

from datax_rt.component.registry import ComponentRegistry
from datax_rt.schemas.v1.chain import SignalChainModel
from datax_rt.yaml import load_yaml

from .pipeline import ChainPass, run_pipeline


def load_signal_chain(
    path: Path,
    registry: ComponentRegistry,
) -> SignalChainModel:
    """Load a signal chain YAML and return the fully-validated model.

    Raises:
            pydantic.ValidationError: If the YAML does not match the schema.
            ChainValidationError: If any pipeline pass fails.
    """
    model = SignalChainModel.model_validate(load_yaml(path))
    ctx = {"registry": registry, "yaml_dir": path.resolve().parent}
    return run_pipeline(model, ctx)
