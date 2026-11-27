/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/bm/uart_stream_port.hpp"

#include "core/logging.hpp"
#include "core/thread.hpp"

extern "C" {
#include <errno.h>

#include "cdc_acm.h"
#include "max32690.h"
#include "maxim_uart.h"
#include "maxim_usb_uart.h"
#include "no_os_uart.h"
int acm_present(void);
}

DXRT_LOG_MODULE_REGISTER(bm_uart_stream_port, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    // USB CDC-ACM extra config (vid/pid). Populated by usb_cdc(); the no-OS USB
    // driver keeps a single global gadget instance, so one slot suffices.
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
    max_usb_uart_init_param g_bm_usb_uart_extra = {};

    bool is_usb_ops(const void* platform_ops)
    {
        return platform_ops == &max_usb_uart_ops;
    }

} // namespace

NoosUartStreamPort::NoosUartStreamPort(const no_os_uart_init_param& init_param)
{
    no_os_uart_init_param param = init_param;
    // No-op on the USB path; needed for a real HW UART (see header).
    param.asynchronous_rx = true;
    m_is_usb = is_usb_ops(param.platform_ops);

    int32_t ret = no_os_uart_init(&m_uart, &param);
    if (ret != 0) {
        DXRT_LOG_ERR("no_os_uart_init failed: %d", static_cast<int>(ret));
        m_uart = nullptr;
    }
}

atl::UniquePtr<NoosUartStreamPort>
NoosUartStreamPort::usb_cdc(uint16_t vid, uint16_t pid, uint32_t baud)
{
    g_bm_usb_uart_extra.vid = vid;
    g_bm_usb_uart_extra.pid = pid;

    no_os_uart_init_param init_param = {
        .device_id = 0,
        .irq_id = USB_IRQn,
        .asynchronous_rx = true,
        .baud_rate = baud,
        .size = NO_OS_UART_CS_8,
        .parity = NO_OS_UART_PAR_NO,
        .stop = NO_OS_UART_STOP_1_BIT,
        .platform_ops = &max_usb_uart_ops,
        .extra = &g_bm_usb_uart_extra,
    };

    return atl::make_unique<NoosUartStreamPort>(init_param);
}

NoosUartStreamPort::~NoosUartStreamPort()
{
    if (m_uart != nullptr) {
        no_os_uart_remove(m_uart);
        m_uart = nullptr;
    }
}

bool NoosUartStreamPort::write(atl::Span<const uint8_t> bytes)
{
    if (bytes.empty()) {
        return true;
    }
    if (m_uart == nullptr) {
        return false;
    }

    // USB CDC-ACM: acm_write() busy-loops when the TX FIFO is full and the host
    // hasn't opened the port (DTE not asserted). Gate on acm_present() to avoid
    // that unbounded spin. If DTE is transiently deasserted, do a bounded wait
    // rather than silently dropping the frame.
    if (m_is_usb && !acm_present()) {
        DXRT_LOG_DBG("write: %u B, acm not present — waiting", static_cast<unsigned>(bytes.size()));
        uint32_t waited = 0;
        while (!acm_present() && waited < m_write_timeout_ms) {
            Thread::sleep_ms(1);
            ++waited;
        }
        if (!acm_present()) {
            DXRT_LOG_WRN(
                "write: timed out waiting for DTE (%u ms), dropping %u B",
                static_cast<unsigned>(m_write_timeout_ms),
                static_cast<unsigned>(bytes.size())
            );
            return false;
        }
        DXRT_LOG_DBG("write: DTE asserted after %u ms", static_cast<unsigned>(waited));
    }

    size_t sent = 0;
    while (sent < bytes.size()) {
        int32_t ret = no_os_uart_write(m_uart, bytes.data() + sent, bytes.size() - sent);
        if (ret < 0) {
            DXRT_LOG_ERR("no_os_uart_write error: %d", static_cast<int>(ret));
            return false;
        }
        if (ret == 0) {
            DXRT_LOG_ERR("no_os_uart_write made no progress");
            return false;
        }
        sent += static_cast<size_t>(ret);
    }

    return true;
}

size_t NoosUartStreamPort::read_some(atl::Span<uint8_t> dst)
{
    if (m_uart == nullptr || dst.empty()) {
        return 0;
    }

    uint32_t want = dst.size();

    if (m_is_usb) {
        // acm_read() blocks until the full count; clamp to what is buffered.
        int avail = acm_canread();
        if (avail <= 0) {
            return 0;
        }
        if (static_cast<uint32_t>(avail) < want) {
            want = static_cast<uint32_t>(avail);
        }
    }

    int32_t ret = no_os_uart_read(m_uart, dst.data(), want);
    if (ret <= 0) {
        return 0;
    }
    return static_cast<size_t>(ret);
}

} // namespace ADI::dxrt
