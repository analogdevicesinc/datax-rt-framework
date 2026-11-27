/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "modules/stream_port.hpp"

namespace ADI::dxrt {

/// POSIX serial port backend using termios.
///
/// write() blocks until all bytes are sent via ::write() loop.
/// read_some() is non-blocking (VMIN=0, VTIME=0).
class PosixUartPort final : public StreamPort
{
public:
    PosixUartPort(const char* path, uint32_t baud);
    ~PosixUartPort() override;

    PosixUartPort(const PosixUartPort&) = delete;
    PosixUartPort& operator=(const PosixUartPort&) = delete;

    bool write(atl::Span<const uint8_t> bytes) override;
    size_t read_some(atl::Span<uint8_t> dst) override;

    [[nodiscard]] bool is_open() const { return m_fd >= 0; }

    /// False once a hard write error (EPIPE/ECONNRESET/...) is observed. A raw
    /// serial line has no true "peer close" signal, so this reflects only fatal
    /// I/O errors; it lets the link's blocking loops bail out.
    [[nodiscard]] bool is_connected() const override { return m_fd >= 0 && m_connected; }

private:
    int m_fd = -1;
    bool m_connected = true;
};

} // namespace ADI::dxrt
