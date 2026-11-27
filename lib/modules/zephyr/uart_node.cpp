/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/net_buf.h>
#include <zephyr/sys/printk.h>

#include "atl/memory.hpp"


extern "C" {
/** Need to figure out how to make this generic */
#define UART_DEVICE_NAME DT_ALIAS(testuart)

/** Device name based on alias */
static const struct device* const uart_dev = DEVICE_DT_GET(UART_DEVICE_NAME);
}

#include "modules/zephyr/uart_node.hpp"

using namespace ADI::dxrt;

/** 100 MS timeout on read. */
#define UART_TIMEOUT_100_MS (1000U)

/** Number of bytes for the read buffer. */
#define UART_READ_SIZE (16U)
#define UART_NUM_BUFFER_ELEMS (256U)
#define UART_SIZE_BUFFER_ELEMS (4U)
#define UART_BUF_SIZE (UART_NUM_BUFFER_ELEMS * UART_SIZE_BUFFER_ELEMS)

static uint8_t uart_rx_input_buffer[UART_BUF_SIZE];

void uart_user_data_callback(const struct device* dev, void* user_data)
{
    auto* node = static_cast<UARTNode*>(user_data);
    auto output = node->get_output();
    uint32_t idx = output->elements();
    uint8_t c = 0;
    int cnt = 0;

    if (output != nullptr) {
        uart_irq_rx_disable(dev);
        /* Read all of the data until fifo is empty. If data is full set the full flag.*/
        while (idx < output->size()) {
            if (uart_fifo_read(dev, &c, 1) == 0) {
                break;
            }
            cnt++;
            uart_rx_input_buffer[idx++] = c;
        }

        if (cnt > 0) {
            output->mark_filled();
            // if (output->elements() < output->size()) {
            uart_irq_rx_enable(dev);
        }
        // }
    }
}

UARTNode::UARTNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    /* Check if device is ready. */
    if (!device_is_ready(uart_dev)) {
        printk("Error: UART device is not ready!\n");
        return;
    }

    stop();

    printf("UART NODE CREATED\n");

    /* Setup callback. */
    // uart_irq_callback_user_data_set(uart_dev, uart_user_data_callback, this);
    // uart_irq_rx_enable(uart_dev);
}

UARTNode::~UARTNode()
{
    stop();
}

bool UARTNode::configure(RcBuffer input, atl::Span<const ParameterValue> /*params*/)
{
    m_input = atl::move(input);
    printf("UARTNode configured with input buffer of size %zu\n", m_input->size());
    return true;
}

void UARTNode::start()
{
    // return;
    /* Start reading asynchronously */
    // if (m_input != nullptr && m_output != nullptr) {
    //     if (uart_rx_enable(uart_dev, m_output->data(), m_output->size(), UART_TIMEOUT_100_MS)
    //         != 0) {
    //         printk("Error: Failed to enable receiving\n");
    //     }
    // }
}

void UARTNode::stop()
{
    /* Disable the UART read. */
    // uart_rx_disable(uart_dev);
}

void UARTNode::pause()
{
    /* Set a variable with state. Don't pause the interrupts in case they keep coming,
     * just throw the data away. */
    // uart_rx_disable(uart_dev);
}

void UARTNode::resume()
{
    /* Clear pause state. */
    if (m_input != nullptr) {
        // if (uart_rx_enable(uart_dev, m_output->data(), m_output->size(), UART_TIMEOUT_100_MS)
        //     != 0) {
        //     printk("Error: Failed to enable receiving\n");
        // }
    }
}

void UARTNode::poll()
{
    if (m_input == nullptr || m_input->is_empty()) {
        return;
    }

    auto* data = (uint32_t*) m_input->data();
    printf("received %d bytes\n", m_input->elements());
    for (uint32_t i = 0; i < m_input->elements(); i++) {
        // uart_poll_out(uart_dev, data[i]);
        printf("%d ", data[i]);
    }
    printf("\n");
    m_input->mark_empty();
}