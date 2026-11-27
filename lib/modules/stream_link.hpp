/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"
#include "atl/option.hpp"
#include "atl/vector.hpp"
#include "core/atomic.hpp"
#include "core/message_codec.hpp"
#include "core/message_link.hpp"
#include "core/mutex.hpp"
#include "modules/stream_frame_codec.hpp"
#include "modules/stream_port.hpp"

namespace ADI::dxrt {

class StreamLink final : public MessageLink,
                         private FrameCodec::Listener
{
public:
    StreamLink(HostId host_id, atl::UniquePtr<StreamPort> port, HostId manager_host);
    ~StreamLink() override = default;

    [[nodiscard]] HostId get_host_id() const override;

    bool connect(atl::Span<const HostId> hosts_to_connect) override;

    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const ControlMessage& msg) const override;
    bool send(const DataMessage& msg) const override;
    bool send(const NodeInfoMessage& msg) const override;
    bool send(const SetParamMessage& msg) const override;
    bool send(const TapMessage& msg) const override;
    // NOLINTEND(modernize-use-nodiscard)

    void set_listener(HostMessageHandler* cm, PipelineMessageHandler* pm) override;
    void poll() const override;

    void set_flow_window(uint16_t window);
    void set_handshake_timeout(uint32_t timeout_ms);
    void set_drain_duration(uint32_t ms);

private:
    // Frames of the link itself; message frames carry a message_codec::MessageType
    enum class FrameType : uint8_t
    {
        Hello = message_codec::FIRST_LINK_TYPE,
        HelloAck,
        Credit
    };

    static constexpr size_t CREDIT_SIZE = 4;
    static constexpr uint32_t DEFAULT_FLOW_TIMEOUT_MS = 5000;

    // FrameCodec::Listener
    void on_frame(uint8_t type, const uint8_t* payload, size_t len) override;

    template<typename Msg>
    bool send_message(const Msg& msg) const;
    template<Routable M>
    bool send_unicast(const M& msg) const;
    bool send_typed(uint8_t type, const uint8_t* payload, size_t len) const;
    bool handshake();
    enum class PumpResult : uint8_t
    {
        Drained,
        Empty,
        Contended
    };

    PumpResult pump_rx() const;
    void flush_credits() const;

    void ensure_tx_capacity(size_t needed) const;

    [[nodiscard]] bool is_link_ready() const { return m_peer_hello_seen && m_peer_ack_seen; }

    [[nodiscard]] uint32_t in_flight() const
    {
        return m_data_sent.load(MemoryOrder::Acquire) - m_data_acked.load(MemoryOrder::Acquire);
    }

    HostId m_host_id;
    HostId m_manager_host;
    atl::Option<HostId> m_peer{};
    mutable atl::UniquePtr<StreamPort> m_port;
    mutable FrameCodec m_codec;

    HostMessageHandler* m_host_listener = nullptr;
    PipelineMessageHandler* m_pipeline_listener = nullptr;

    // Handshake
    uint32_t m_handshake_timeout_ms = 0;
    uint32_t m_drain_ms = 200;
    bool m_peer_hello_seen = false;
    bool m_peer_ack_seen = false;

    // TX critical section: protects m_tx_buf + m_port->write()
    mutable Mutex<void> m_tx_mutex;
    mutable atl::Vector<uint8_t> m_tx_buf;

    // Single-pumper guard for RX path
    AtomicFlag m_rx_active;

    // Flow control (atomic for cross-thread access)
    uint16_t m_window = 2;
    Atomic<uint32_t> m_data_sent{0};
    Atomic<uint32_t> m_data_acked{0};
    Atomic<uint32_t> m_data_consumed{0};
    Atomic<uint32_t> m_data_ack_sent{0};
};

} // namespace ADI::dxrt
