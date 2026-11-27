/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "modules/stream_port.hpp"

namespace ADI::dxrt {

/// TCP-backed StreamPort for talking to a peer over a TCP connection.
///
/// Connects as a client to host:port over SOCK_STREAM. The byte stream is
/// framed by StreamLink's own SYNC/LEN protocol, so it behaves exactly
/// like a serial link from the link's point of view.
///
/// write() blocks until all bytes are sent (spins on EAGAIN).
/// read_some() is non-blocking (socket set O_NONBLOCK).
class PosixTcpStreamPort final : public StreamPort
{
public:
    PosixTcpStreamPort(const char* host, uint16_t port);
    ~PosixTcpStreamPort() override;

    PosixTcpStreamPort(const PosixTcpStreamPort&) = delete;
    PosixTcpStreamPort& operator=(const PosixTcpStreamPort&) = delete;

    bool write(atl::Span<const uint8_t> bytes) override;
    size_t read_some(atl::Span<uint8_t> dst) override;

    [[nodiscard]] bool is_open() const { return m_fd >= 0; }

    /// False once the peer has closed the connection (read() returned 0 / EOF)
    /// or a hard write error (EPIPE/ECONNRESET/...) was observed.
    [[nodiscard]] bool is_connected() const override { return m_fd >= 0 && m_connected; }

private:
    int m_fd = -1;
    bool m_connected = true;
};

} // namespace ADI::dxrt
