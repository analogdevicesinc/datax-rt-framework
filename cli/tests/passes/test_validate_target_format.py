# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Tests for the validate_target_format pass."""

from __future__ import annotations

import pytest

from datax_rt.chain._types import ChainValidationError
from datax_rt.chain.passes import validate_target_format
from datax_rt.schemas.v1.chain import SignalChainModel


def _model(target: str) -> SignalChainModel:
    return SignalChainModel.model_validate(
        {
            "version": "1.0",
            "name": "test-chain",
            "platform": "zephyr",
            "targets": [{"id": "t1", "target": target, "role": "parent"}],
            "chains": [{"id": "c1", "target": "t1", "nodes": [{"id": "gain"}]}],
        }
    )


@pytest.mark.parametrize("target", ["nosuchboard", "native_sim", "board//sub", "a/b/c/d"])
def test_malformed_target_fails_with_hint(target: str) -> None:
    with pytest.raises(ChainValidationError) as exc_info:
        validate_target_format(_model(target))
    error = exc_info.value.errors[0]
    assert "[target t1] " in error
    assert target in error
    assert "; for example 'apard32690/max32690/m4'" in error


@pytest.mark.parametrize("target", ["host", "host/x86_64", "board/soc/sub"])
def test_well_formed_targets_pass(target: str) -> None:
    model = _model(target)
    assert validate_target_format(model) is model
