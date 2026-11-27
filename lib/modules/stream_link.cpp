/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/stream_link.hpp"

#include "core/link_messages.hpp"
#include "core/logging.hpp"
#include "core/thread.hpp"

DXRT_LOG_MODULE_REGISTER(stream_link, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

namespace {

void put_u32_le(uint8_t* dst, uint32_t val)
{
    dst[0] = static_cast<uint8_t>(val);
    dst[1] = static_cast<uint8_t>(val >> 8);
    dst[2] = static_cast<uint8_t>(val >> 16);
    dst[3] = static_cast<uint8_t>(val >> 24);
}

uint32_t get_u32_le(const uint8_t* src)
{
    return static_cast<uint32_t>(src[0]) | (static_cast<uint32_t>(src[1]) << 8)
        | (static_cast<uint32_t>(src[2]) << 16) | (static_cast<uint32_t>(src[3]) << 24);
}

} // namespace

// =============================================================================
// StreamLink implementation
// =============================================================================

StreamLink::StreamLink(HostId host_id, atl::UniquePtr<StreamPort> port, HostId manager_host) :
    m_host_id(host_id),
    m_manager_host(manager_host),
    m_port(atl::move(port)),
    m_codec(this)
{
}

HostId StreamLink::get_host_id() const
{
    return m_host_id;
}

bool StreamLink::connect(atl::Span<const HostId> hosts_to_connect)
{
    for (auto host : hosts_to_connect) {
        if (host != m_host_id) {
            if (m_peer.is_some()) {
                DXRT_LOG_WRN("StreamLink: multiple remote hosts specified, using first");
                break;
            }
            m_peer = atl::Some(host);
        }
    }

    if (m_handshake_timeout_ms == 0 || m_peer.is_none()) {
        return true;
    }

    return handshake();
}

bool StreamLink::handshake()
{
    const uint32_t drain_ms = m_drain_ms;
    constexpr uint32_t resend_interval_ms = 20;
    constexpr uint32_t poll_interval_ms = 1;

    if (!m_port->is_connected()) {
        DXRT_LOG_ERR("StreamLink: peer %u link down before handshake", m_peer.get_or(0));
        return false;
    }

    {
        uint8_t scratch[64];
        for (uint32_t waited = 0; waited < drain_ms; waited += poll_interval_ms) {
            while (m_port->read_some({scratch, sizeof(scratch)}) > 0) {}
            Thread::sleep_ms(poll_interval_ms);
        }
    }
    m_peer_hello_seen = false;
    m_peer_ack_seen = false;
    // HELLO and ACK carry no payload: until the peer's HELLO arrives (on_frame() lifts this),
    // drop any header with a length, so stray bytes can't swallow the peer's frames
    m_codec.set_max_payload(0);

    uint32_t elapsed_ms = 0;
    uint32_t since_send_ms = resend_interval_ms;

    while (!is_link_ready()) {
        if (!m_port->is_connected()) {
            DXRT_LOG_ERR("StreamLink: peer %u disconnected during handshake", m_peer.get_or(0));
            return false;
        }

        if (since_send_ms >= resend_interval_ms) {
            send_typed(static_cast<uint8_t>(FrameType::Hello), nullptr, 0);
            since_send_ms = 0;
        }

        uint8_t scratch[64];
        size_t n;
        while ((n = m_port->read_some({scratch, sizeof(scratch)})) > 0) {
            m_codec.feed(scratch, n);
        }

        if (is_link_ready()) {
            break;
        }

        if (elapsed_ms >= m_handshake_timeout_ms) {
            DXRT_LOG_ERR(
                "StreamLink: handshake with peer %u timed out after %u ms",
                m_peer.get_or(0),
                m_handshake_timeout_ms
            );
            return false;
        }

        Thread::sleep_ms(poll_interval_ms);
        elapsed_ms += poll_interval_ms;
        since_send_ms += poll_interval_ms;
    }

    DXRT_LOG_INF("StreamLink: handshake with peer %u complete", m_peer.get_or(0));
    return true;
}

void StreamLink::set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline)
{
    m_host_listener = host;
    m_pipeline_listener = pipeline;
}

void StreamLink::set_flow_window(uint16_t window)
{
    m_window = (window == 0) ? 1 : window;
}

void StreamLink::set_handshake_timeout(uint32_t timeout_ms)
{
    m_handshake_timeout_ms = timeout_ms;
}

void StreamLink::set_drain_duration(uint32_t ms)
{
    m_drain_ms = ms;
}

// =============================================================================
// TX helpers
// =============================================================================

void StreamLink::ensure_tx_capacity(size_t needed) const
{
    if (m_tx_buf.size() < needed) {
        m_tx_buf.resize(needed);
    }
}

bool StreamLink::send_typed(uint8_t type, const uint8_t* payload, size_t len) const
{
    auto guard = m_tx_mutex.lock();
    ensure_tx_capacity(FrameCodec::overhead() + len);
    size_t frame_len = m_codec.build_frame(type, payload, len, m_tx_buf.data());
    return m_port->write({m_tx_buf.data(), frame_len});
}

template<typename Msg>
bool StreamLink::send_message(const Msg& msg) const
{
    const size_t max_payload = message_codec::max_size(msg);
    auto guard = m_tx_mutex.lock();
    ensure_tx_capacity(FrameCodec::overhead() + max_payload);
    uint8_t* payload_start = m_tx_buf.data() + FrameCodec::payload_offset();
    size_t payload_len = message_codec::serialize(msg, payload_start);
    size_t frame_len = m_codec.build_frame(
        static_cast<uint8_t>(message_codec::type_of(msg)),
        payload_start,
        payload_len,
        m_tx_buf.data()
    );
    return m_port->write({m_tx_buf.data(), frame_len});
}

template<Routable M>
bool StreamLink::send_unicast(const M& msg) const
{
    if (msg.dest_host == m_host_id) {
        if (m_host_listener) {
            detail::deliver_local(m_host_listener, msg);
        }
        return true;
    }
    return m_peer.is_some() && send_message(msg);
}

// =============================================================================
// send() overloads
// =============================================================================

bool StreamLink::send(const ControlMessage& msg) const
{
    if (msg.dest_host.is_none() || msg.dest_host.get_unsafe() == m_host_id) {
        if (m_host_listener) {
            m_host_listener->on_control_message(msg);
        }
        if (msg.dest_host.is_some()) {
            return true;
        }
        if (m_peer.is_none()) {
            return true;
        }
    }

    if (m_peer.is_none()) {
        DXRT_LOG_WRN("StreamLink: no peer connected, cannot send control");
        return false;
    }

    return send_message(msg);
}

bool StreamLink::send(const DataMessage& msg) const
{
    if (msg.dest_host == m_host_id) {
        if (m_host_listener) {
            detail::deliver_local(m_host_listener, msg);
        }
        return true;
    }

    if (m_peer.is_none()) {
        DXRT_LOG_WRN("StreamLink: no peer connected, cannot send data");
        return false;
    }

    const bool gated = (msg.data != nullptr);

    if (gated && in_flight() >= m_window) {
        constexpr uint32_t poll_interval_ms = 1;
        const uint32_t timeout_ms =
            (m_handshake_timeout_ms != 0) ? m_handshake_timeout_ms : DEFAULT_FLOW_TIMEOUT_MS;
        uint32_t waited_ms = 0;
        while (in_flight() >= m_window) {
            if (!m_port->is_connected()) {
                DXRT_LOG_WRN("StreamLink: peer disconnected while waiting for credits");
                return false;
            }
            const uint32_t before = in_flight();
            flush_credits();
            const PumpResult pr = pump_rx();
            if (in_flight() < m_window) {
                break;
            }
            if (pr == PumpResult::Contended) {
                Thread::sleep_ms(poll_interval_ms);
            } else if (pr == PumpResult::Empty && in_flight() >= before) {
                if (waited_ms >= timeout_ms) {
                    DXRT_LOG_WRN(
                        "StreamLink: data send stalled (no credits) after %u ms", timeout_ms
                    );
                    return false;
                }
                Thread::sleep_ms(poll_interval_ms);
                waited_ms += poll_interval_ms;
            } else {
                waited_ms = 0;
            }
        }
    }

    // Count it before the write: the peer's credit for it can be handled before write() returns
    if (gated) {
        m_data_sent.fetch_add(1, MemoryOrder::AcqRel);
    }
    const bool ok = send_message(msg);
    if (!ok && gated) {
        m_data_sent.fetch_sub(1, MemoryOrder::AcqRel);
    }
    return ok;
}

bool StreamLink::send(const NodeInfoMessage& msg) const
{
    if (m_pipeline_listener && m_host_id == m_manager_host) {
        m_pipeline_listener->on_node_info(msg);
        return true;
    }

    if (m_peer.is_none()) {
        return true;
    }

    return send_message(msg);
}

bool StreamLink::send(const SetParamMessage& msg) const
{
    return send_unicast(msg);
}

bool StreamLink::send(const TapMessage& msg) const
{
    return send_unicast(msg);
}

// =============================================================================
// poll() + RX
// =============================================================================

void StreamLink::poll() const
{
    pump_rx();
    flush_credits();
}

StreamLink::PumpResult StreamLink::pump_rx() const
{
    if (m_rx_active.test_and_set(MemoryOrder::Acquire)) {
        return PumpResult::Contended;
    }

    uint8_t scratch[256];
    size_t total = 0;
    size_t n;
    while ((n = m_port->read_some({scratch, sizeof(scratch)})) > 0) {
        m_codec.feed(scratch, n);
        total += n;
    }

    m_rx_active.clear(MemoryOrder::Release);
    return (total > 0) ? PumpResult::Drained : PumpResult::Empty;
}

void StreamLink::flush_credits() const
{
    uint32_t consumed = m_data_consumed.load(MemoryOrder::Acquire);
    uint32_t ack_sent = m_data_ack_sent.load(MemoryOrder::Relaxed);
    if (consumed == ack_sent || m_peer.is_none()) {
        return;
    }
    uint8_t body[CREDIT_SIZE];
    put_u32_le(body, consumed);
    if (send_typed(static_cast<uint8_t>(FrameType::Credit), body, CREDIT_SIZE)) {
        m_data_ack_sent.store(consumed, MemoryOrder::Release);
    }
}

// =============================================================================
// Frame dispatch (FrameCodec::Listener)
// =============================================================================

void StreamLink::on_frame(uint8_t type, const uint8_t* payload, size_t len)
{
    if (type < message_codec::FIRST_LINK_TYPE) {
        const message_codec::Dispatched dispatched =
            message_codec::dispatch(type, payload, len, m_host_listener, m_pipeline_listener);
        if (dispatched == message_codec::Dispatched::Block) {
            m_data_consumed.fetch_add(1, MemoryOrder::AcqRel);
        }
        return;
    }

    switch (static_cast<FrameType>(type)) {
        case FrameType::Credit: {
            if (len >= CREDIT_SIZE) {
                uint32_t granted = get_u32_le(payload);
                uint32_t acked = m_data_acked.load(MemoryOrder::Acquire);
                uint32_t sent = m_data_sent.load(MemoryOrder::Acquire);
                if (granted - acked <= sent - acked) {
                    m_data_acked.store(granted, MemoryOrder::Release);
                }
            } else {
                DXRT_LOG_WRN("Credit frame too short (%zu bytes), ignoring", len);
            }
            break;
        }
        case FrameType::Hello:
            m_peer_hello_seen = true;
            m_codec.set_max_payload(FrameCodec::MAX_FRAME_LEN);
            send_typed(static_cast<uint8_t>(FrameType::HelloAck), nullptr, 0);
            break;
        case FrameType::HelloAck: m_peer_ack_seen = true; break;
        default: DXRT_LOG_WRN("Unknown message type %u", static_cast<unsigned>(type)); break;
    }
}
