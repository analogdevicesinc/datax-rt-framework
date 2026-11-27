/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "udp_frame_sink_node.hpp"

#include "alif/modules/rgb8.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(udp_frame_sink, DXRT_LOG_LEVEL);

#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
// In C++ the functions net_if_mcast_monitor() and fs_statvfs() hide their structs
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#include <zephyr/net/net_if.h>
#include <zephyr/net/socket.h>
#pragma GCC diagnostic pop
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

using namespace ADI::dxrt;

namespace {

constexpr size_t HEADER_SIZE = 4 * sizeof(uint16_t);
// One Ethernet frame: 1500 bytes minus the IPv4 and UDP headers
constexpr size_t DATAGRAM_SIZE = 1472;
constexpr int64_t LINK_WARN_MS = 10000;

uint8_t datagram[DATAGRAM_SIZE];

} // namespace

UdpFrameSinkNode::~UdpFrameSinkNode()
{
    if (m_sock >= 0) {
        zsock_close(m_sock);
    }
}

bool UdpFrameSinkNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    for (const auto& p : params) {
        if (p.name == PARAM_MODE) {
            const atl::StringView mode = p.value;
            if (mode != MODE_FRAME && mode != MODE_BLOCK) {
                DXRT_LOG_ERR("mode '%s': frame or block", p.value.c_str());
                return false;
            }
            m_block = mode == MODE_BLOCK;
        } else if (p.name == PARAM_LOCAL_PORT) {
            m_local_port = p.value.parse<uint16_t>().get_or(m_local_port);
        } else if (p.name == PARAM_PEER_PORT) {
            m_peer_port = p.value.parse<uint16_t>().get_or(m_peer_port);
        } else if (p.name == PARAM_SCALE) {
            m_scale = p.value.parse<uint32_t>().get_or(m_scale);
        } else if (p.name == PARAM_FORWARD) {
            // "true", or "True" as the codegen writes a YAML boolean, or "1"
            const atl::StringView forward = p.value;
            m_forward =
                forward == "true" || forward == "True" || forward == "TRUE" || forward == "1";
        }
    }

    m_input = atl::move(input);
    m_output = nullptr;
    if (m_input == nullptr) {
        return false;
    }
    if (m_forward) {
        m_output = atl::make_rc<Buffer>(m_input->get_cfg());
        if (m_output == nullptr) {
            return false;
        }
    }
    if (m_block) {
        if (sizeof(uint16_t) + m_input->size() > DATAGRAM_SIZE) {
            DXRT_LOG_ERR(
                "a %u B block doesn't fit a datagram", static_cast<unsigned>(m_input->size())
            );
            return false;
        }
        return true;
    }
    const uint32_t element_size = m_input->get_cfg().element_size;
    if ((element_size != sizeof(uint8_t) && element_size != sizeof(Rgb8))
        || m_input->layout() != BufferLayout::Deinterleaved || m_scale == 0) {
        return false;
    }
    m_planes = element_size == sizeof(Rgb8) ? 3 : 1;
    m_width = m_input->elements_per_channel() / m_scale;
    m_height = m_input->channels() / m_scale;
    if (m_width == 0 || m_height == 0 || m_height * m_planes > UINT16_MAX) {
        return false;
    }
    m_rows_per_datagram = (DATAGRAM_SIZE - HEADER_SIZE) / m_width;
    if (m_rows_per_datagram == 0) {
        DXRT_LOG_ERR("a %u-pixel row doesn't fit a datagram", m_width);
        return false;
    }
    DXRT_LOG_INF(
        "frames of %ux%u%s", m_width, m_height, m_planes == 3 ? " RGB, as 3 planes" : " grey"
    );
    return true;
}

bool UdpFrameSinkNode::open()
{
    net_if* const iface = net_if_get_default();
    if (iface == nullptr || !net_if_is_up(iface)) {
        const int64_t now = k_uptime_get();
        if (m_link_warned_ms < 0 || now - m_link_warned_ms >= LINK_WARN_MS) {
            DXRT_LOG_WRN("waiting for the Ethernet link, dropping frames");
            m_link_warned_ms = now;
        }
        return false;
    }

    net_sockaddr_in local{};
    local.sin_family = NET_AF_INET;
    local.sin_port = net_htons(m_local_port);
    net_sockaddr_in remote{};
    remote.sin_family = NET_AF_INET;
    remote.sin_port = net_htons(m_peer_port);
    zsock_inet_pton(NET_AF_INET, CONFIG_NET_CONFIG_PEER_IPV4_ADDR, &remote.sin_addr);
    m_sock = zsock_socket(NET_AF_INET, NET_SOCK_DGRAM, NET_IPPROTO_UDP);
    if (m_sock < 0) {
        DXRT_LOG_ERR("socket: %d", errno);
        return false;
    }
    if (zsock_bind(m_sock, reinterpret_cast<net_sockaddr*>(&local), sizeof(local)) != 0
        || zsock_connect(m_sock, reinterpret_cast<net_sockaddr*>(&remote), sizeof(remote)) != 0) {
        DXRT_LOG_ERR("socket setup: %d", errno);
        zsock_close(m_sock);
        m_sock = -1;
        return false;
    }
    DXRT_LOG_INF(
        "streaming from udp port %u to %s:%u",
        m_local_port,
        CONFIG_NET_CONFIG_PEER_IPV4_ADDR,
        m_peer_port
    );
    return true;
}

void UdpFrameSinkNode::send_frame()
{
    sys_put_le16(m_frame, &datagram[0]);
    sys_put_le16(static_cast<uint16_t>(m_width), &datagram[4]);
    sys_put_le16(static_cast<uint16_t>(m_height * m_planes), &datagram[6]);
    // The rows of all planes, plane after plane
    const uint32_t total = m_height * m_planes;
    for (uint32_t line = 0; line < total;) {
        const uint32_t rows = MIN(m_rows_per_datagram, total - line);
        sys_put_le16(static_cast<uint16_t>(line), &datagram[2]);
        uint8_t* payload = &datagram[HEADER_SIZE];
        for (uint32_t i = 0; i < rows; i++, payload += m_width) {
            const uint32_t plane = (line + i) / m_height;
            const uint32_t src_row = ((line + i) % m_height) * m_scale;
            if (m_planes == 1) {
                const uint8_t* src = m_input->channel_data<uint8_t>(src_row);
                if (m_scale == 1) {
                    memcpy(payload, src, m_width);
                } else {
                    for (uint32_t x = 0; x < m_width; x++) {
                        payload[x] = src[x * m_scale];
                    }
                }
                continue;
            }
            const Rgb8* src = m_input->channel_data<Rgb8>(src_row);
            const uint8_t Rgb8::* channel = plane == 0 ? &Rgb8::r
                : plane == 1                           ? &Rgb8::g
                                                       : &Rgb8::b;
            for (uint32_t x = 0; x < m_width; x++) {
                payload[x] = src[x * m_scale].*channel;
            }
        }
        // Blocks while the TX buffers are used up
        if (zsock_send(m_sock, datagram, HEADER_SIZE + rows * m_width, 0) < 0) {
            DXRT_LOG_ERR("send: %d", errno);
            return;
        }
        line += rows;
    }
}

void UdpFrameSinkNode::send_block()
{
    const size_t bytes = m_input->size();
    sys_put_le16(m_frame, &datagram[0]);
    memcpy(&datagram[sizeof(uint16_t)], m_input->data(), bytes);
    if (zsock_send(m_sock, datagram, sizeof(uint16_t) + bytes, 0) < 0) {
        DXRT_LOG_ERR("send: %d", errno);
    }
}

void UdpFrameSinkNode::poll()
{
    // Forwarding waits until the next node took the last block
    if (!m_input->is_filled() || (m_output != nullptr && m_output->is_filled())) {
        return;
    }
    // Numbered before sending, dropped blocks included, so the numbers count the blocks
    m_frame++;
    if (m_sock >= 0 || open()) {
        if (m_block) {
            send_block();
        } else {
            send_frame();
        }
    }
    if (m_output != nullptr) {
        // Hands the block on without a copy; fill_from() copies if the buffers can't be swapped
        if (!m_input->swap(*m_output)) {
            m_output->fill_from(*m_input);
        }
        m_output->mark_filled();
    }
    m_input->mark_empty();
}
