/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "base.hpp"

int main()
{
    return dxrt_package_dependencies_base() == 1 ? 0 : 1;
}
