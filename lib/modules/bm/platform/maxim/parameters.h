/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef __PARAMETERS_H__
#define __PARAMETERS_H__

#define INTC_DEVICE_ID 0
#define UART_DEVICE_ID 0
#define UART_BAUDRATE 57600
#define UART_IRQ_ID USB_IRQn
#define UART_EXTRA &iio_demo_usb_uart_extra_ip
#define UART_OPS &max_usb_uart_ops

#endif /* __PARAMETERS_H__ */