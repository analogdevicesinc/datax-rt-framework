/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/posix/uart_stream_port.hpp"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "core/logging.hpp"
#include "core/thread.hpp"

DXRT_LOG_MODULE_REGISTER(posix_uart_port, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    speed_t baud_to_speed(uint32_t baud)
    {
        switch (baud) {
            case 9600: return B9600; // NOLINT(bugprone-branch-clone)
            case 19200: return B19200;
            case 38400: return B38400;
            case 57600: return B57600;
            case 115200: return B115200;
            case 230400: return B230400;
#if !defined(__APPLE__)
            // macOS termios stops at 230400; Linux defines the higher rates.
            case 460800: return B460800;
            case 500000: return B500000;
            case 576000: return B576000;
            case 921600: return B921600;
            case 1000000: return B1000000;
            case 1152000: return B1152000;
            case 1500000: return B1500000;
            case 2000000: return B2000000;
            case 2500000: return B2500000;
            case 3000000: return B3000000;
            case 3500000: return B3500000;
            case 4000000: return B4000000;
#endif
            default: return B115200;
        }
    }

} // namespace

PosixUartPort::PosixUartPort(const char* path, uint32_t baud)
{
    m_fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (m_fd < 0) {
        DXRT_LOG_ERR("Failed to open %s: %s", path, strerror(errno));
        return;
    }

    struct termios tty{};
    cfmakeraw(&tty);

    speed_t speed = baud_to_speed(baud);
    cfsetispeed(&tty, speed);
    cfsetospeed(&tty, speed);

    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_cflag &= ~CRTSCTS;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(m_fd, TCSANOW, &tty) != 0) {
        DXRT_LOG_ERR("tcsetattr failed: %s", strerror(errno));
        close(m_fd);
        m_fd = -1;
        return;
    }
    // Until tcsetattr(), the port ran with its previous settings (cooked, echo on for a fresh
    // port): drop the input that arrived meanwhile and any echo of it still queued
    tcflush(m_fd, TCIOFLUSH);
}

PosixUartPort::~PosixUartPort()
{
    if (m_fd >= 0) {
        close(m_fd);
    }
}

bool PosixUartPort::write(atl::Span<const uint8_t> bytes)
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
                // TX buffer full: yield instead of a tight spin so a backed-up
                // link doesn't pin a core, then retry.
                Thread::yield();
                continue;
            }
            DXRT_LOG_ERR("UART write error: %s", strerror(errno));
            m_connected = false;
            return false;
        }
        sent += static_cast<size_t>(ret);
    }

    return true;
}

size_t PosixUartPort::read_some(atl::Span<uint8_t> dst)
{
    if (m_fd < 0) {
        return 0;
    }

    ssize_t ret = ::read(m_fd, dst.data(), dst.size());
    if (ret < 0) {
        if (errno == EAGAIN) {
            return 0;
        }
        DXRT_LOG_ERR("UART read error: %s", strerror(errno));
        m_connected = false;
        return 0;
    }
    return static_cast<size_t>(ret);
}

} // namespace ADI::dxrt
