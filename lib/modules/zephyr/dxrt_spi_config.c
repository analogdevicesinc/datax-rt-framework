/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/*
 * Minimal stub driver for dxrt-spi-config device tree node.
 * This driver creates a device instance so that DEVICE_DT_GET() works.
 * The actual configuration is read directly from DT properties in spi_node.cpp.
 */

#include <zephyr/device.h>
#include <zephyr/kernel.h>

#define DT_DRV_COMPAT adi_dxrt_spi_config

static int dxrt_spi_config_init(const struct device* dev)
{
    ARG_UNUSED(dev);
    return 0;
}

#define DXRT_SPI_CONFIG_DEFINE(inst) \
    DEVICE_DT_INST_DEFINE( \
        inst, \
        dxrt_spi_config_init, \
        NULL, \
        NULL, \
        NULL, \
        POST_KERNEL, \
        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, \
        NULL \
    )

DT_INST_FOREACH_STATUS_OKAY(DXRT_SPI_CONFIG_DEFINE)