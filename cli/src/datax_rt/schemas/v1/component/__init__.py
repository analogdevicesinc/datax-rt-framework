# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component schema models — v1."""

from .build import *
from .dataflow import *
from .include import *
from .model import *
from .parameters import *
from .template import *


def json_schema() -> dict:
    """Return the JSON Schema for a component descriptor."""
    return ComponentModel.model_json_schema()
