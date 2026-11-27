/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <ethosu_driver.h>
#include <stdint.h>
#include <zephyr/devicetree.h>

/*
 * Where other bus masters, the NPU among them, see this core's TCMs: the SE loads the HP at
 * 0x50000000 and the HE at 0x58000000 (the toolkit's TOC), the DTCM follows 8 MiB later.
 */
#if defined(CONFIG_SOC_AE822FA0E5597LS0_RTSS_HP)
#    define TCM_GLOBAL 0x50000000U
#elif defined(CONFIG_SOC_AE822FA0E5597LS0_RTSS_HE)
#    define TCM_GLOBAL 0x58000000U
#else
#    error "Ethos-U address remap: not an Ensemble E8 RTSS core"
#endif
#define ITCM_LOCAL DT_REG_ADDR(DT_NODELABEL(itcm))
#define ITCM_SIZE DT_REG_SIZE(DT_NODELABEL(itcm))
#define ITCM_GLOBAL TCM_GLOBAL
#define DTCM_LOCAL DT_REG_ADDR(DT_NODELABEL(dtcm))
#define DTCM_SIZE DT_REG_SIZE(DT_NODELABEL(dtcm))
#define DTCM_GLOBAL (TCM_GLOBAL + 0x00800000U)

/*
 * The core driver hands the NPU the CPU's addresses for the command stream, the weights and the
 * tensor arena; the TCMs the NPU only reaches at their global aliases. Overrides the driver's
 * weak identity mapping.
 */
uint64_t ethosu_address_remap(uint64_t address, int index)
{
    (void) index;
    /* Unsigned: below the base wraps to past the size */
    if (address - ITCM_LOCAL < ITCM_SIZE) {
        return ITCM_GLOBAL + (address - ITCM_LOCAL);
    }
    if (address - DTCM_LOCAL < DTCM_SIZE) {
        return DTCM_GLOBAL + (address - DTCM_LOCAL);
    }
    return address;
}
