/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"

namespace ADI::dxrt {

uint16_t crc16_ccitt(const uint8_t* data, size_t len, uint16_t seed = 0xFFFF);

class FrameCodec
{
public:
    struct Listener
    {
        virtual ~Listener() = default;
        virtual void on_frame(uint8_t type, const uint8_t* payload, size_t len) = 0;
    };

    explicit FrameCodec(Listener* listener);

    void feed(const uint8_t* data, size_t len);

    // Build a frame into dst. Returns bytes written.
    // dst must have at least overhead() + payload_len bytes.
    size_t build_frame(uint8_t type, const uint8_t* payload, size_t payload_len, uint8_t* dst);

    static constexpr size_t SYNC_SIZE = 2;
    static constexpr size_t LEN_SIZE = 4;
    static constexpr size_t TYPE_SIZE = 1;
    static constexpr size_t CRC_SIZE = 2;
    static constexpr size_t HEADER_SIZE = SYNC_SIZE + LEN_SIZE + TYPE_SIZE;

    static constexpr uint32_t MAX_FRAME_LEN = 65536;

    static constexpr size_t overhead() { return HEADER_SIZE + CRC_SIZE; }

    static constexpr size_t payload_offset() { return HEADER_SIZE; }

    void reset();

    // Drop any frame with a longer payload while it's still in its header
    void set_max_payload(uint32_t max) { m_max_payload = max; }

private:
    enum class State : uint8_t
    {
        HuntSync,
        ReadHeader,
        ReadPayload,
        ReadCrc
    };

    static constexpr uint8_t SYNC0 = 0xA5;
    static constexpr uint8_t SYNC1 = 0x5A;
    static constexpr uint16_t CRC_SEED = 0xFFFF;

    Listener* m_listener;
    uint32_t m_max_payload = MAX_FRAME_LEN;
    State m_state = State::HuntSync;
    bool m_got_sync0 = false;

    uint8_t m_header_buf[LEN_SIZE + TYPE_SIZE]{};
    size_t m_header_filled = 0;

    atl::UniquePtr<uint8_t[]> m_assembly;
    size_t m_assembly_capacity = 0;
    uint32_t m_assembly_filled = 0;
    uint32_t m_expected_len = 0;
    uint8_t m_cur_type = 0;

    uint8_t m_crc_buf[CRC_SIZE]{};
    size_t m_crc_filled = 0;
};

} // namespace ADI::dxrt
