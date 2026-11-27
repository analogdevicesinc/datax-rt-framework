/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/stream_frame_codec.hpp"

#include <string.h>

#if defined(DXRT_PLATFORM_ZEPHYR) && defined(CONFIG_CRC) && defined(CONFIG_CRC16)
#    define USE_ZEPHYR_CRC16
#    include <zephyr/sys/crc.h>
#endif

#include "atl/algorithm.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(stream_frame_codec, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    uint16_t get_u16_le(const uint8_t* src)
    {
        return static_cast<uint16_t>(
            static_cast<uint16_t>(src[0])
            | static_cast<uint16_t>(static_cast<uint16_t>(src[1]) << 8)
        );
    }

    uint32_t get_u32_le(const uint8_t* src)
    {
        return static_cast<uint32_t>(src[0]) | (static_cast<uint32_t>(src[1]) << 8)
            | (static_cast<uint32_t>(src[2]) << 16) | (static_cast<uint32_t>(src[3]) << 24);
    }

    void put_u16_le(uint8_t* dst, uint16_t val)
    {
        dst[0] = static_cast<uint8_t>(val);
        dst[1] = static_cast<uint8_t>(val >> 8);
    }

    void put_u32_le(uint8_t* dst, uint32_t val)
    {
        dst[0] = static_cast<uint8_t>(val);
        dst[1] = static_cast<uint8_t>(val >> 8);
        dst[2] = static_cast<uint8_t>(val >> 16);
        dst[3] = static_cast<uint8_t>(val >> 24);
    }

} // namespace

uint16_t crc16_ccitt(const uint8_t* data, size_t len, uint16_t seed)
{
#ifdef USE_ZEPHYR_CRC16
    return ::crc16_ccitt(seed, data, len);
#else
    uint16_t crc = seed;
    for (size_t i = 0; i < len; i++) {
        crc = static_cast<uint16_t>(crc ^ (static_cast<uint16_t>(data[i]) << 8));
        for (int bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000U) != 0) {
                crc = static_cast<uint16_t>((static_cast<uint32_t>(crc) << 1) ^ 0x1021U);
            } else {
                crc = static_cast<uint16_t>(static_cast<uint32_t>(crc) << 1);
            }
        }
    }
    return crc;
#endif
}

FrameCodec::FrameCodec(Listener* listener) : m_listener(listener) {}

void FrameCodec::reset()
{
    m_state = State::HuntSync;
    m_got_sync0 = false;
    m_header_filled = 0;
    m_assembly_filled = 0;
    m_crc_filled = 0;
}

void FrameCodec::feed(const uint8_t* data, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        uint8_t byte = data[i];

        switch (m_state) {
            case State::HuntSync:
                if (!m_got_sync0) {
                    if (byte == SYNC0) {
                        m_got_sync0 = true;
                    }
                } else {
                    if (byte == SYNC1) {
                        m_state = State::ReadHeader;
                        m_header_filled = 0;
                        m_got_sync0 = false;
                    } else if (byte == SYNC0) {
                        // Stay looking for SYNC1
                    } else {
                        m_got_sync0 = false;
                    }
                }
                break;

            case State::ReadHeader:
                m_header_buf[m_header_filled++] = byte;
                if (m_header_filled == sizeof(m_header_buf)) {
                    m_expected_len = get_u32_le(m_header_buf);
                    m_cur_type = m_header_buf[LEN_SIZE];

                    if (m_expected_len > m_max_payload) {
                        DXRT_LOG_WRN(
                            "Frame length %u exceeds %u, dropping", m_expected_len, m_max_payload
                        );
                        m_state = State::HuntSync;
                        break;
                    }

                    if (m_expected_len > m_assembly_capacity) {
                        m_assembly.reset(new uint8_t[m_expected_len]);
                        m_assembly_capacity = m_expected_len;
                    }

                    m_assembly_filled = 0;
                    m_crc_filled = 0;
                    m_state = (m_expected_len == 0) ? State::ReadCrc : State::ReadPayload;
                }
                break;

            case State::ReadPayload: {
                const size_t n = atl::min(len - i, size_t{m_expected_len - m_assembly_filled});
                memcpy(m_assembly.get() + m_assembly_filled, data + i, n);
                m_assembly_filled += static_cast<uint32_t>(n);
                i += n - 1;
                if (m_assembly_filled == m_expected_len) {
                    m_crc_filled = 0;
                    m_state = State::ReadCrc;
                }
                break;
            }

            case State::ReadCrc:
                m_crc_buf[m_crc_filled++] = byte;
                if (m_crc_filled == CRC_SIZE) {
                    uint16_t crc = crc16_ccitt(&m_cur_type, 1, CRC_SEED);
                    crc = crc16_ccitt(m_assembly.get(), m_expected_len, crc);
                    const uint16_t received = get_u16_le(m_crc_buf);
                    if (crc == received) {
                        if (m_listener) {
                            m_listener->on_frame(
                                m_cur_type,
                                (m_expected_len > 0) ? m_assembly.get() : nullptr,
                                m_expected_len
                            );
                        }
                    } else {
                        DXRT_LOG_DBG(
                            "Frame CRC mismatch (got %u, want %u), dropping", received, crc
                        );
                    }
                    m_state = State::HuntSync;
                }
                break;
        }
    }
}

size_t
FrameCodec::build_frame(uint8_t type, const uint8_t* payload, size_t payload_len, uint8_t* dst)
{
    constexpr size_t PAYLOAD_OFFSET = SYNC_SIZE + LEN_SIZE + TYPE_SIZE;

    dst[0] = SYNC0;
    dst[1] = SYNC1;
    put_u32_le(dst + SYNC_SIZE, static_cast<uint32_t>(payload_len));
    dst[SYNC_SIZE + LEN_SIZE] = type;

    if (payload_len > 0 && payload != dst + PAYLOAD_OFFSET) {
        memcpy(dst + PAYLOAD_OFFSET, payload, payload_len);
    }

    uint16_t crc = crc16_ccitt(&type, 1, CRC_SEED);
    crc = crc16_ccitt(dst + PAYLOAD_OFFSET, payload_len, crc);
    put_u16_le(dst + PAYLOAD_OFFSET + payload_len, crc);

    return overhead() + payload_len;
}

} // namespace ADI::dxrt
