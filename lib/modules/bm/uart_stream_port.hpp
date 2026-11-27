/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"
#include "modules/stream_port.hpp"

extern "C" {
struct no_os_uart_desc;
struct no_os_uart_init_param;
}

namespace ADI::dxrt {

/// Bare-metal (no-OS) UART port backend for StreamLink.
///
/// Wraps the no-OS UART API (`no_os_uart_*`). Two link types are supported:
///
///  - **Hardware UART** (`max_uart_ops`): opened with `asynchronous_rx = true`,
///    so an IRQ handler feeds a software FIFO. read_some() drains it via
///    no_os_uart_read() and never blocks (driver returns -EAGAIN when empty).
///
///  - **USB CDC-ACM** (`max_usb_uart_ops`, the same link the IIO link uses,
///    enumerating as /dev/ttyACM* on the host): no_os_uart_read() maps to the
///    *blocking* acm_read(), so read_some() first queries acm_canread() and only
///    requests the bytes already buffered, keeping the call non-blocking.
///
/// TX in both modes forwards to the blocking no_os_uart_write(), which parks
/// until every byte has been handed to the peripheral.
class NoosUartStreamPort final : public StreamPort
{
public:
    /// Adopts a caller-provided init param verbatim (device-specific `extra`,
    /// platform_ops, etc.). `asynchronous_rx` is forced on so read_some() stays
    /// non-blocking regardless of the caller's setting. USB CDC-ACM ports are
    /// detected automatically from `platform_ops`.
    explicit NoosUartStreamPort(const no_os_uart_init_param& init_param);

    /// Opens the MAX32690 USB CDC-ACM gadget (via `max_usb_uart_ops`) with the
    /// given USB vid/pid — the same port the IIO link uses. `baud` is a
    /// CDC line-coding hint only; USB throughput is not gated by it.
    static atl::UniquePtr<NoosUartStreamPort> usb_cdc(uint16_t vid, uint16_t pid, uint32_t baud);

    ~NoosUartStreamPort() override;

    NoosUartStreamPort(const NoosUartStreamPort&) = delete;
    NoosUartStreamPort& operator=(const NoosUartStreamPort&) = delete;

    /// Blocking: forwards to no_os_uart_write() until all bytes are sent.
    /// For USB CDC-ACM, waits up to `m_write_timeout_ms` for the host to
    /// assert DTE (open the port) before giving up.
    bool write(atl::Span<const uint8_t> bytes) override;

    /// Non-blocking: returns bytes copied (0 if none available).
    size_t read_some(atl::Span<uint8_t> dst) override;

    /// True once the UART descriptor was successfully initialized.
    [[nodiscard]] bool is_connected() const override { return m_uart != nullptr; }

    void set_write_timeout_ms(uint32_t ms) { m_write_timeout_ms = ms; }

private:
    struct no_os_uart_desc* m_uart = nullptr;
    bool m_is_usb = false;
    uint32_t m_write_timeout_ms = 2000;
};

} // namespace ADI::dxrt
