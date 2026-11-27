/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <zephyr/device.h>
#include <zephyr/kernel.h>

#define DT_DRV_COMPAT adi_dxrt_i2c_config

static int dxrt_i2c_config_init( // NOLINT(clang-diagnostic-unused-function)
    const struct device* dev
)
{
    ARG_UNUSED(dev);
    return 0;
}

#define DXRT_I2C_CONFIG_DEFINE(inst) \
    DEVICE_DT_INST_DEFINE( \
        inst, \
        dxrt_i2c_config_init, \
        NULL, \
        NULL, \
        NULL, \
        POST_KERNEL, \
        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, \
        NULL \
    );

DT_INST_FOREACH_STATUS_OKAY(DXRT_I2C_CONFIG_DEFINE)
