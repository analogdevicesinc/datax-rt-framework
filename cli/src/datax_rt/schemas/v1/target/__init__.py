# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Target schema models — v1."""

from .soc import LinkProfile, PortSlotProfile, SocCatalog, SocModel, SubsystemProfile

__all__ = [
    "LinkProfile",
    "PortSlotProfile",
    "SocCatalog",
    "SocModel",
    "SubsystemProfile",
]
