/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/ring_buffer.h>

#include "modules/stream_port.hpp"

namespace ADI::dxrt {

/// Zephyr ISR-driven UART port backend.
///
/// RX: interrupt-driven into a ring buffer.
/// TX: write() blocks on a semaphore until the ISR finishes clocking out all bytes.
class ZephyrUartPort final : public StreamPort
{
public:
    ZephyrUartPort(const struct device* dev, uint32_t baud);
    ~ZephyrUartPort() override;

    ZephyrUartPort(const ZephyrUartPort&) = delete;
    ZephyrUartPort& operator=(const ZephyrUartPort&) = delete;

    /// Blocking: parks on TX semaphore until all bytes are clocked out.
    bool write(atl::Span<const uint8_t> bytes) override;

    /// Non-blocking: drains ring buffer, returns bytes copied.
    size_t read_some(atl::Span<uint8_t> dst) override;

private:
    static void isr_handler(const struct device* dev, void* user_data);

    static constexpr size_t RX_BUFFER_SIZE = 1024;

    const struct device* m_dev;

    struct ring_buf m_rx_ringbuf;
    uint8_t m_rx_buffer[RX_BUFFER_SIZE];
    bool m_rx_throttled = false;

    struct k_sem m_tx_sem;
    const uint8_t* m_tx_buf = nullptr;
    size_t m_tx_total_len = 0;
    size_t m_tx_sent_len = 0;
};

} // namespace ADI::dxrt
