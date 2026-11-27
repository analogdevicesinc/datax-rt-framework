/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/span.hpp"

namespace ADI::dxrt {

/// Abstract byte-I/O backend for StreamLink.
///
/// Concrete implementations provide platform-specific stream access
/// (Zephyr ISR-driven UART, POSIX termios, TCP sockets, etc.).
class StreamPort
{
public:
    virtual ~StreamPort() = default;

    /// Blocking write. Does not return until every byte has been clocked onto
    /// the wire (Zephyr: parks on TX semaphore; POSIX: blocking ::write loop).
    /// Returns false on hard error.
    virtual bool write(atl::Span<const uint8_t> bytes) = 0;

    /// Non-blocking read. Copies up to dst.size() currently-available bytes
    /// into dst and returns the count (0 if none available). Never blocks.
    virtual size_t read_some(atl::Span<uint8_t> dst) = 0;

    /// Whether the underlying link is still usable. Backends that can detect a
    /// peer disconnect (TCP EOF, a hard write error) return false once the link
    /// is down so the link's blocking loops bail out instead of hanging.
    /// The default assumes an always-connected link (e.g. a raw serial line or
    /// an in-memory test fake).
    [[nodiscard]] virtual bool is_connected() const { return true; }
};

} // namespace ADI::dxrt
