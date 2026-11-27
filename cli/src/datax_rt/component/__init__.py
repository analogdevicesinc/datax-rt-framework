# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Component domain — registry, transforms, and parameter validation."""

from __future__ import annotations

from datax_rt.component.loader import load_component as load_component
from datax_rt.component.loader import load_registry as load_registry
from datax_rt.component.registry import ComponentRegistry as ComponentRegistry
from datax_rt.component.validation import ComponentRules as ComponentRules
