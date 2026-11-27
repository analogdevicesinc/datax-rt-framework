/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

extern "C" {
#include "maxim_uart.h"
#include "maxim_uart_stdio.h"
#include "no_os_uart.h"
}

namespace ADI::dxrt {

// Brings up UART0 as the stdio console on APARD32690. Call before the first log
// line — if this fails there is no output sink for printf/DXRT_LOG_*.
inline bool init_console()
{
    constexpr uint8_t UART_ID = 0;
    constexpr uint32_t BAUD = 115200;

    static max_uart_init_param extra = {
        .flow = MAX_UART_FLOW_DIS,
        .vssel = MXC_GPIO_VSSEL_VDDIO,
    };

    static no_os_uart_desc* uart = nullptr;

    no_os_uart_init_param param = {
        .device_id = UART_ID,
        .irq_id = UART0_IRQn,
        .asynchronous_rx = false,
        .baud_rate = BAUD,
        .size = NO_OS_UART_CS_8,
        .parity = NO_OS_UART_PAR_NO,
        .stop = NO_OS_UART_STOP_1_BIT,
        .platform_ops = &max_uart_ops,
        .extra = &extra,
    };

    if (no_os_uart_init(&uart, &param) != 0) {
        uart = nullptr;
        return false;
    }

    no_os_uart_stdio(uart);
    return true;
}

} // namespace ADI::dxrt
