/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "base.hpp"

int dxrt_module_dependency_skip_child()
{
    return dxrt_module_dependency_skip_base() + 1;
}