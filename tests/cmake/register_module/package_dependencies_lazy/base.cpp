/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DXRT_LINKED_PKG
#    error "linked_pkg was not linked into base_module"
#endif

int dxrt_package_dependencies_base()
{
    return DXRT_LINKED_PKG;
}
