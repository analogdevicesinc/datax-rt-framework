/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/string.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Sends blocks over UDP to the net config's peer. Two modes ("mode"):
//   frame  8-bit frames (one channel per row), whole rows per datagram, each led by four
//          little-endian uint16_t: frame number, first row, width, height. A grey frame (uint8_t)
//          goes as it is; an RGB frame (Rgb8) as three planes, R, G and B, one after the other:
//          rows 0 to height - 1 of the red plane, then those of green and blue, so the header's
//          height is three times the frame's. "scale" N sends every Nth pixel of every Nth row:
//          a frame a 1/N^2 of the size, for a preview that keeps up with the link
//   block  any buffer, one datagram per block: a little-endian uint16_t block number, then the
//          buffer's bytes as they are in memory (little-endian on the Cortex-M)
// Blocks that arrive before the link is up are dropped, but numbered. With "forward" the node
// passes each block on after sending it, so it can sit in the middle of a chain.
class UdpFrameSinkNode : public Node
{
public:
    static constexpr atl::StringView PARAM_MODE = "mode";
    static constexpr atl::StringView PARAM_LOCAL_PORT = "local_port";
    static constexpr atl::StringView PARAM_PEER_PORT = "peer_port";
    static constexpr atl::StringView PARAM_FORWARD = "forward";
    static constexpr atl::StringView PARAM_SCALE = "scale";
    static constexpr atl::StringView MODE_FRAME = "frame";
    static constexpr atl::StringView MODE_BLOCK = "block";

    static constexpr uint16_t PEER_PORT = 5014;
    // Fixed by default, so a PC firewall rule can name it
    static constexpr uint16_t LOCAL_PORT = 5000;

    UdpFrameSinkNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    ~UdpFrameSinkNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        static constexpr DynamicParameter params[] = {
            {.name = PARAM_MODE},
            {.name = PARAM_LOCAL_PORT},
            {.name = PARAM_PEER_PORT},
            {.name = PARAM_FORWARD},
            {.name = PARAM_SCALE},
        };
        return params;
    }

    void poll() override;

private:
    bool open();
    void send_frame();
    void send_block();

    bool m_block = false;
    bool m_forward = false;
    // Frame mode: 1 for grey, 3 for RGB
    uint32_t m_planes = 1;
    // Frame mode: the sent frame is the input's 1/m_scale in each direction
    uint32_t m_scale = 1;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    uint16_t m_local_port = LOCAL_PORT;
    uint16_t m_peer_port = PEER_PORT;
    int m_sock = -1;
    uint16_t m_frame = 0;
    uint32_t m_rows_per_datagram = 0;
    int64_t m_link_warned_ms = -1;
};

} // namespace ADI::dxrt
