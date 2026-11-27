# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Signal chain pipeline orchestration."""

from __future__ import annotations

__all__ = ["ChainPass", "run_pipeline"]

from typing import Any

from datax_rt.schemas.v1.chain import SignalChainModel

from ._types import ChainPass
from .passes import (
    check_compatibility,
    check_dataflow,
    check_topology,
    inject_chain_parameters,
    inject_component_defaults,
    inject_target_defaults,
    resolve_external_paths,
    resolve_iio_config,
    resolve_node_id,
    validate_parameters,
    validate_target_format,
    validate_targets,
)

PIPELINE: list[ChainPass] = [
    resolve_node_id,
    inject_chain_parameters,
    inject_component_defaults,
    resolve_external_paths,
    resolve_iio_config,
    inject_target_defaults,
    validate_targets,
    validate_target_format,
    validate_parameters,
    check_compatibility,
    check_topology,
    check_dataflow,
]


def run_pipeline(
    model: SignalChainModel,
    ctx: dict[str, Any],
    passes: list[ChainPass] = PIPELINE,
) -> SignalChainModel:
    """Run passes sequentially, threading the model through each pass.

    Each pass receives the model returned by the previous pass.
    A pass raising ChainValidationError stops the pipeline.
    """
    for p in passes:
        model = p(model, **ctx)
    return model
