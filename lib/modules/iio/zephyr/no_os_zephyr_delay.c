/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <zephyr/kernel.h>

void no_os_mdelay(uint32_t msecs)
{
    k_sleep(K_MSEC(msecs));
}
