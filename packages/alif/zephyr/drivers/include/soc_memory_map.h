/*
 * Copyright (c) 2026 Analog Devices, Inc.
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef DXRT_ALIF_SOC_MEMORY_MAP_H_
#define DXRT_ALIF_SOC_MEMORY_MAP_H_

/*
 * local_to_global() for Alif's CPI driver. Frames go to system memory, which has the same address
 * for every master; TCMs are not supported.
 */

#include <stdint.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/__assert.h>

static inline uint32_t local_to_global(const volatile void* local_addr)
{
    const uintptr_t addr = (uintptr_t) local_addr;

    __ASSERT(
        addr - DT_REG_ADDR(DT_NODELABEL(itcm)) >= DT_REG_SIZE(DT_NODELABEL(itcm))
            && addr - DT_REG_ADDR(DT_NODELABEL(dtcm)) >= DT_REG_SIZE(DT_NODELABEL(dtcm)),
        "CPI frames must be in system memory, not a TCM"
    );
    return (uint32_t) addr;
}

#endif
