/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/posix/tcp_stream_port.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/logging.hpp"
#include "core/thread.hpp"

DXRT_LOG_MODULE_REGISTER(posix_tcp_stream_port, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

PosixTcpStreamPort::PosixTcpStreamPort(const char* host, uint16_t port)
{
    m_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (m_fd < 0) {
        DXRT_LOG_ERR("Failed to create socket: %s", strerror(errno));
        return;
    }

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        DXRT_LOG_ERR("Invalid host address: %s", host);
        close(m_fd);
        m_fd = -1;
        return;
    }

    if (connect(m_fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) != 0) {
        DXRT_LOG_ERR("Failed to connect to %s:%u: %s", host, port, strerror(errno));
        close(m_fd);
        m_fd = -1;
        return;
    }

    // Make read_some() non-blocking; the write loop spins on EAGAIN.
    int flags = fcntl(m_fd, F_GETFL, 0);
    if (flags < 0 || fcntl(m_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        DXRT_LOG_ERR("Failed to set O_NONBLOCK: %s", strerror(errno));
        close(m_fd);
        m_fd = -1;
        return;
    }

    // Disable Nagle so small framed messages go out immediately.
    int one = 1;
    if (setsockopt(m_fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one)) != 0) {
        DXRT_LOG_ERR("Failed to set TCP_NODELAY: %s", strerror(errno));
    }
}

PosixTcpStreamPort::~PosixTcpStreamPort()
{
    if (m_fd >= 0) {
        close(m_fd);
    }
}

bool PosixTcpStreamPort::write(atl::Span<const uint8_t> bytes)
{
    if (m_fd < 0) {
        return false;
    }

    size_t total = bytes.size();
    size_t sent = 0;

    while (sent < total) {
        ssize_t ret = ::write(m_fd, bytes.data() + sent, total - sent);
        if (ret < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN) {
                // Send buffer full: yield instead of a tight spin so a backed-up
                // socket doesn't pin a core, then retry. A dead peer surfaces as
                // EPIPE/ECONNRESET below, not endless EAGAIN.
                Thread::yield();
                continue;
            }
            DXRT_LOG_ERR("TCP write error: %s", strerror(errno));
            m_connected = false;
            return false;
        }
        sent += static_cast<size_t>(ret);
    }

    return true;
}

size_t PosixTcpStreamPort::read_some(atl::Span<uint8_t> dst)
{
    if (m_fd < 0) {
        return 0;
    }

    ssize_t ret = ::read(m_fd, dst.data(), dst.size());
    if (ret < 0) {
        if (errno == EAGAIN) {
            return 0;
        }
        DXRT_LOG_ERR("TCP read error: %s", strerror(errno));
        m_connected = false;
        return 0;
    }
    if (ret == 0) {
        // A zero-length read on a stream socket means the peer performed an
        // orderly close (EOF). Distinct from EAGAIN (no bytes yet): mark the
        // link down so the link's blocking loops bail out.
        m_connected = false;
        return 0;
    }
    return static_cast<size_t>(ret);
}

} // namespace ADI::dxrt
