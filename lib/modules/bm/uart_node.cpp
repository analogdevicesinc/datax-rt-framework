/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/bm/uart_node.hpp"

#include "core/logging.hpp"
#include "iio_app_executor.hpp"
extern "C" {
// #include "iio_app.h"
#include "iio.h"
#include "inttypes.h"
#include "maxim_gpio.h"
#include "maxim_uart.h"
#include "maxim_uart_stdio.h"
#include "maxim_usb_uart.h"
#include "no_os_uart.h"
#include "no_os_util.h"
}
#include "parameter.hpp"

DXRT_LOG_MODULE_REGISTER(uart_node, DXRT_LOG_LEVEL);


struct max_uart_init_param iio_uart_extra_ip = {.flow = UART_FLOW_DIS};

#define INTC_DEVICE_ID 0
#define UART_DEVICE_ID 0
#define UART_BAUDRATE 115200
#define UART_IRQ_ID USB_IRQn
#define UART_OPS &max_uart_ops
#define UART_EXTRA &iio_uart_extra_ip


struct no_os_uart_init_param iio_uart_ip = {
    .device_id = UART_DEVICE_ID,
    .irq_id = UART_IRQ_ID,
    .asynchronous_rx = true,
    .baud_rate = UART_BAUDRATE,
    .size = NO_OS_UART_CS_8,
    .parity = NO_OS_UART_PAR_NO,
    .stop = NO_OS_UART_STOP_1_BIT,
    .platform_ops = UART_OPS,
    .extra = UART_EXTRA,
};

no_os_uart_desc* uart_desc;

using namespace ADI::dxrt;

UARTNode::UARTNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    // init uart
    no_os_uart_init(&uart_desc, &iio_uart_ip);
}

UARTNode::~UARTNode() = default;

void UARTNode::start()
{
    execute_ops();

    m_output->mark_filled();
}

void UARTNode::poll()
{
    if (m_input->is_filled()) {
        char* processedData = new char[8];
        auto* in = (uint16_t*) m_input->data();

        for (int i = 0; i < m_input->elements() / 2; i++) {
            sprintf(processedData, "%" PRIu16 "  ", in[i]);
            no_os_uart_write(uart_desc, (uint8_t*) processedData, 8);
        }

        memcpy(m_output->data(), m_input->data(), m_input->elements());

        delete[] processedData;
    }
}

void UARTNode::stop() {}

void UARTNode::pause() {}

void UARTNode::resume() {}
