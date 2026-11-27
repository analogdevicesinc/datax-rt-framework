/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/uart_stream_port.hpp"

#include <zephyr/irq.h>

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(zephyr_uart_port, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

ZephyrUartPort::ZephyrUartPort(const struct device* dev, uint32_t baud) : m_dev(dev)
{
    struct uart_config cfg = {
        .baudrate = baud,
        .parity = UART_CFG_PARITY_NONE,
        .stop_bits = UART_CFG_STOP_BITS_1,
        .data_bits = UART_CFG_DATA_BITS_8,
        .flow_ctrl = UART_CFG_FLOW_CTRL_NONE,
    };

    uart_configure(m_dev, &cfg);

    ring_buf_init(&m_rx_ringbuf, sizeof(m_rx_buffer), m_rx_buffer);
    k_sem_init(&m_tx_sem, 0, 1);

    uart_irq_callback_user_data_set(m_dev, isr_handler, this);
    uart_irq_rx_enable(m_dev);
}

ZephyrUartPort::~ZephyrUartPort()
{
    uart_irq_rx_disable(m_dev);
    uart_irq_tx_disable(m_dev);
}

void ZephyrUartPort::isr_handler(const struct device* dev, void* user_data)
{
    auto* self = static_cast<ZephyrUartPort*>(user_data);

    for (uart_irq_update(dev); uart_irq_is_pending(dev); uart_irq_update(dev)) {
        if (!self->m_rx_throttled && uart_irq_rx_ready(dev)) {
            uint8_t buffer[64];
            size_t space = ring_buf_space_get(&self->m_rx_ringbuf);
            size_t len = (space < sizeof(buffer)) ? space : sizeof(buffer);

            if (len == 0) {
                uart_irq_rx_disable(dev);
                self->m_rx_throttled = true;
                continue;
            }

            int recv_len = uart_fifo_read(dev, buffer, len);
            if (recv_len < 0) {
                continue;
            }

            int rb_len = ring_buf_put(&self->m_rx_ringbuf, buffer, recv_len);
            if (rb_len < recv_len) {
                DXRT_LOG_ERR("Drop %u bytes", recv_len - rb_len);
            }
        }

        if (uart_irq_tx_ready(dev)) {
            if (self->m_tx_buf && self->m_tx_sent_len < self->m_tx_total_len) {
                int sent = uart_fifo_fill(
                    dev,
                    &self->m_tx_buf[self->m_tx_sent_len],
                    self->m_tx_total_len - self->m_tx_sent_len
                );

                if (sent > 0) {
                    self->m_tx_sent_len += sent;
                }

                if (self->m_tx_sent_len == self->m_tx_total_len) {
                    uart_irq_tx_disable(dev);
                    self->m_tx_buf = nullptr;
                    k_sem_give(&self->m_tx_sem);
                }
            } else {
                uart_irq_tx_disable(dev);
            }
        }
    }
}

bool ZephyrUartPort::write(atl::Span<const uint8_t> bytes)
{
    if (bytes.empty()) {
        // Nothing to send: never arm the TX IRQ or park on the semaphore, which
        // would otherwise block forever (the ISR only gives the semaphore after
        // clocking out at least one byte).
        return true;
    }

    if (m_tx_buf != nullptr) {
        DXRT_LOG_WRN("UART TX conflict");
        return false;
    }

    k_sem_reset(&m_tx_sem);
    m_tx_buf = bytes.data();
    m_tx_total_len = bytes.size();
    m_tx_sent_len = 0;

    uart_irq_tx_enable(m_dev);
    k_sem_take(&m_tx_sem, K_FOREVER);

    return true;
}

size_t ZephyrUartPort::read_some(atl::Span<uint8_t> dst)
{
    unsigned int key = irq_lock();
    uint32_t bytes_read = ring_buf_get(&m_rx_ringbuf, dst.data(), dst.size());
    irq_unlock(key);

    if (m_rx_throttled && bytes_read > 0) {
        m_rx_throttled = false;
        uart_irq_rx_enable(m_dev);
    }

    return bytes_read;
}

} // namespace ADI::dxrt
