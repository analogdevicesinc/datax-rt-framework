# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""DataflowInterfaceModel model — signal dtype contract for a component."""

from __future__ import annotations

__all__ = ["DataflowModel"]

import re
from typing import Annotated

from pydantic import AfterValidator, ConfigDict

from datax_rt.core import DType
from datax_rt.schemas.base import StrictModel

_DTYPE_VALUES: frozenset[str] = frozenset(e.value for e in DType)
_TEMPLATE_ARG_RE = re.compile(r"^[A-Z][A-Za-z0-9_]*$")


def _validate_dtype_ref(v: str) -> str:
    if v in _DTYPE_VALUES:
        return v
    if v.lower() in _DTYPE_VALUES:
        raise ValueError(f"'{v}' is not a valid DType or template argument name")
    if _TEMPLATE_ARG_RE.match(v):
        return v
    raise ValueError(f"'{v}' is not a valid DType or template argument name")


DTypeRef = Annotated[str, AfterValidator(_validate_dtype_ref)]


class DataflowModel(StrictModel):
    """Signal dtype contract determining topological role in a signal chain."""

    model_config = ConfigDict(**StrictModel.model_config, frozen=True)

    input: list[DTypeRef] | None = None
    output: list[DTypeRef] | None = None
