/*
 * Copyright (c) 2026 Analog Devices, Inc.
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * Camera setup the drivers leave to the SE run profile or Alif's clock driver: D-PHY power and
 * clocks, pixel clock dividers (upstream has no set_rate()), and the sensor GPIOs' clock gates.
 */

#include <zephyr/arch/cpu.h>
#include <zephyr/init.h>
#include <zephyr/sys/util.h>

/* VBAT power control, names from Linux's alif-snps-dphy.h */
#define VBAT_PWR_CTRL 0x1A609008U
#define VBAT_RX_DPHY_PWR_MASK BIT(4)
#define VBAT_RX_DPHY_ISO BIT(5)
#define VBAT_DPHY_PLL_PWR_MASK BIT(8)
#define VBAT_DPHY_PLL_ISO BIT(9)
#define VBAT_DPHY_VPH_1P8_PWR_BYP_EN BIT(12)

/* CGU: HFOSC (38.4 MHz, the D-PHY reference) and the D-PHY configuration clock */
#define CGU_CLK_ENA 0x1A602014U
#define CGU_CLK_ENA_E8_CFG BIT(7)
#define CGU_CLK_ENA_HFOSC BIT(23)

/* CLKCTL_PER_SLV (EXPSLV clock control) */
#define GPIO_CTRL(n) (0x4902F080U + 4U * (n))
#define GPIO_CTRL_CKEN 16U

/* CLKCTL_PER_MST (EXPMST clock control): pixel clocks divide SYST_ACLK (400 MHz) */
#define CAMERA_PIXCLK_CTRL 0x4903F000U
#define CSI_PIXCLK_CTRL 0x4903F008U
#define PIXCLK_DIV_MASK GENMASK(24, 16)
/* XVCLK 20 MHz, as Alif's CPI driver asks for */
#define XVCLK_DIV 20U
/* IPI 200 MHz: Alif's clock driver rounds the CSI-2 driver's ~225 MHz request to this */
#define CSI_PIXCLK_DIV 2U

/* Nothing uses the D-PHYs before POST_KERNEL */
static int alif_camera_init(void)
{
    sys_clear_bits(
        VBAT_PWR_CTRL,
        VBAT_RX_DPHY_PWR_MASK | VBAT_RX_DPHY_ISO | VBAT_DPHY_PLL_PWR_MASK | VBAT_DPHY_PLL_ISO
            | VBAT_DPHY_VPH_1P8_PWR_BYP_EN
    );
    sys_set_bits(CGU_CLK_ENA, CGU_CLK_ENA_HFOSC | CGU_CLK_ENA_E8_CFG);

    sys_write32(
        (sys_read32(CAMERA_PIXCLK_CTRL) & ~PIXCLK_DIV_MASK)
            | FIELD_PREP(PIXCLK_DIV_MASK, XVCLK_DIV),
        CAMERA_PIXCLK_CTRL
    );
    sys_write32(
        (sys_read32(CSI_PIXCLK_CTRL) & ~PIXCLK_DIV_MASK)
            | FIELD_PREP(PIXCLK_DIV_MASK, CSI_PIXCLK_DIV),
        CSI_PIXCLK_CTRL
    );

    sys_set_bit(GPIO_CTRL(7), GPIO_CTRL_CKEN);
    sys_set_bit(GPIO_CTRL(14), GPIO_CTRL_CKEN);
    return 0;
}

SYS_INIT(alif_camera_init, PRE_KERNEL_1, 0);
