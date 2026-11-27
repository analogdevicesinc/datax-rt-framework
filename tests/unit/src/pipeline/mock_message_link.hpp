/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/vector.hpp"
#include "core/link_messages.hpp"
#include "core/message_link.hpp"
#include "core/mutex.hpp"

namespace ADI::dxrt::mocks {

/**
 * @brief Mock implementation of MessageLink for testing
 *
 * Records all sent messages for verification and allows injecting
 * control/data messages for testing receiving paths.
 */
class MockMessageLink : public MessageLink
{
public:
    explicit MockMessageLink(HostId host_id) : m_host_id(host_id) {}

    ~MockMessageLink() override = default;

    // MessageLink interface implementation

    [[nodiscard]] HostId get_host_id() const override { return m_host_id; }

    bool connect(atl::Span<const HostId> hosts_to_connect) override
    {
        m_connected = true;
        m_connect_peers.clear();
        for (const auto& h : hosts_to_connect) {
            m_connect_peers.push_back(h);
        }
        if (m_connect_order_counter != nullptr) {
            m_connect_order = (*m_connect_order_counter)++;
        }
        return m_connect_result;
    }

    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const DataMessage& msg) const override
    {
        auto guard = m_lock.lock();
        m_sent_data_messages.push_back(msg);
        return true;
    }

    bool send(const ControlMessage& msg) const override
    {
        {
            auto guard = m_lock.lock();
            m_broadcast_messages.push_back(msg);
        }

        if (!m_control_send_result) {
            return false;
        }
        // Also deliver to local listener if set (simulates how real link works)
        if (m_deliver_broadcasts_to_listener && m_host_listener != nullptr) {
            m_host_listener->on_control_message(msg);
        }
        return true;
    }

    bool send(const NodeInfoMessage& msg) const override
    {
        {
            auto guard = m_lock.lock();
            m_sent_node_info_messages.push_back(msg);
        }

        if (m_deliver_broadcasts_to_listener && m_pipeline_listener != nullptr) {
            m_pipeline_listener->on_node_info(msg);
        }
        return true;
    }

    bool send(const SetParamMessage& msg) const override
    {
        {
            auto guard = m_lock.lock();
            m_sent_set_param_messages.push_back(msg);
        }

        if (m_deliver_broadcasts_to_listener && m_host_listener != nullptr) {
            m_host_listener->on_set_param_message(msg);
        }
        return true;
    }

    bool send(const TapMessage& msg) const override
    {
        {
            auto guard = m_lock.lock();
            m_sent_tap_messages.push_back(msg);
        }

        if (m_deliver_broadcasts_to_listener && m_host_listener != nullptr) {
            m_host_listener->on_tap_message(msg);
        }
        return true;
    }

    // NOLINTEND(modernize-use-nodiscard)

    void set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline) override
    {
        m_host_listener = host;
        m_pipeline_listener = pipeline;
    }

    void poll() const override
    {
        atl::Vector<ControlMessage> ctrl;
        atl::Vector<DataMessage> data;
        atl::Vector<SetParamMessage> params;
        atl::Vector<NodeInfoMessage> infos;
        atl::Vector<TapMessage> taps;
        {
            auto guard = m_lock.lock();
            ctrl = atl::move(m_pending_control_messages);
            data = atl::move(m_pending_data_messages);
            params = atl::move(m_pending_set_param_messages);
            infos = atl::move(m_pending_node_info_messages);
            taps = atl::move(m_pending_tap_messages);
        }

        if (m_host_listener != nullptr) {
            for (const auto& msg : ctrl) {
                m_host_listener->on_control_message(msg);
            }
            for (const auto& msg : data) {
                m_host_listener->on_data_message(msg);
            }
            for (const auto& msg : params) {
                m_host_listener->on_set_param_message(msg);
            }
            for (const auto& msg : taps) {
                m_host_listener->on_tap_message(msg);
            }
        }

        if (m_pipeline_listener != nullptr) {
            for (const auto& msg : infos) {
                m_pipeline_listener->on_node_info(msg);
            }
        }
    }

    // Test helpers

    void inject_control_message(const ControlMessage& msg)
    {
        auto guard = m_lock.lock();
        m_pending_control_messages.push_back(msg);
    }

    void inject_data_message(const DataMessage& msg)
    {
        auto guard = m_lock.lock();
        m_pending_data_messages.push_back(msg);
    }

    void inject_node_info_message(const NodeInfoMessage& msg)
    {
        auto guard = m_lock.lock();
        m_pending_node_info_messages.push_back(msg);
    }

    void inject_set_param_message(const SetParamMessage& msg)
    {
        auto guard = m_lock.lock();
        m_pending_set_param_messages.push_back(msg);
    }

    void inject_tap_message(const TapMessage& msg)
    {
        auto guard = m_lock.lock();
        m_pending_tap_messages.push_back(msg);
    }

    void deliver_control_message_now(const ControlMessage& msg)
    {
        if (m_host_listener != nullptr) {
            m_host_listener->on_control_message(msg);
        }
    }

    void deliver_data_message_now(const DataMessage& msg)
    {
        if (m_host_listener != nullptr) {
            m_host_listener->on_data_message(msg);
        }
    }

    [[nodiscard]] atl::Vector<DataMessage> get_sent_data_messages() const
    {
        auto guard = m_lock.lock();
        return m_sent_data_messages;
    }

    [[nodiscard]] atl::Vector<ControlMessage> get_sent_control_messages() const
    {
        auto guard = m_lock.lock();
        return m_broadcast_messages;
    }

    [[nodiscard]] atl::Vector<NodeInfoMessage> get_sent_node_info_messages() const
    {
        auto guard = m_lock.lock();
        return m_sent_node_info_messages;
    }

    [[nodiscard]] atl::Vector<SetParamMessage> get_sent_set_param_messages() const
    {
        auto guard = m_lock.lock();
        return m_sent_set_param_messages;
    }

    [[nodiscard]] atl::Vector<TapMessage> get_sent_tap_messages() const
    {
        auto guard = m_lock.lock();
        return m_sent_tap_messages;
    }

    [[nodiscard]] bool was_command_broadcast(ControlCommand cmd) const
    {
        auto guard = m_lock.lock();
        for (const auto& msg : m_broadcast_messages) {
            if (msg.command == cmd) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool was_command_broadcast(ControlCommand cmd, ChainId chain_id) const
    {
        return was_command_broadcast_for_chain(cmd, chain_id);
    }

    [[nodiscard]] bool was_command_broadcast_for_chain(ControlCommand cmd, ChainId chain_id) const
    {
        auto guard = m_lock.lock();
        for (const auto& msg : m_broadcast_messages) {
            if (msg.command == cmd && msg.chain_id.is_some()
                && msg.chain_id.get_unsafe() == chain_id) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] size_t broadcast_count() const
    {
        auto guard = m_lock.lock();
        return m_broadcast_messages.size();
    }

    [[nodiscard]] size_t data_message_count() const
    {
        auto guard = m_lock.lock();
        return m_sent_data_messages.size();
    }

    void clear_recorded_messages()
    {
        auto guard = m_lock.lock();
        m_sent_data_messages.clear();
        m_broadcast_messages.clear();
        m_sent_node_info_messages.clear();
        m_sent_set_param_messages.clear();
        m_sent_tap_messages.clear();
    }

    void set_deliver_broadcasts_to_listener(bool deliver)
    {
        m_deliver_broadcasts_to_listener = deliver;
    }

    void set_connect_order_counter(int* counter) { m_connect_order_counter = counter; }

    void set_connect_result(bool result) { m_connect_result = result; }

    // Control sends are still recorded when they fail.
    void set_control_send_result(bool result) { m_control_send_result = result; }

    [[nodiscard]] const atl::Vector<HostId>& get_connect_peers() const { return m_connect_peers; }

    [[nodiscard]] int get_connect_order() const { return m_connect_order; }

    [[nodiscard]] bool was_connected() const { return m_connected; }

    [[nodiscard]] HostMessageHandler* get_host_listener() const { return m_host_listener; }

    [[nodiscard]] PipelineMessageHandler* get_pipeline_listener() const
    {
        return m_pipeline_listener;
    }

private:
    mutable Mutex<void> m_lock;
    HostId m_host_id;
    bool m_connected{false};
    bool m_connect_result{true};
    bool m_control_send_result{true};
    bool m_deliver_broadcasts_to_listener{true};
    int* m_connect_order_counter{nullptr};
    int m_connect_order{-1};
    atl::Vector<HostId> m_connect_peers;

    HostMessageHandler* m_host_listener{nullptr};
    PipelineMessageHandler* m_pipeline_listener{nullptr};

    // Recorded sent messages
    mutable atl::Vector<DataMessage> m_sent_data_messages;
    mutable atl::Vector<ControlMessage> m_broadcast_messages;
    mutable atl::Vector<NodeInfoMessage> m_sent_node_info_messages;
    mutable atl::Vector<SetParamMessage> m_sent_set_param_messages;
    mutable atl::Vector<TapMessage> m_sent_tap_messages;

    // Messages pending delivery via poll()
    mutable atl::Vector<ControlMessage> m_pending_control_messages;
    mutable atl::Vector<DataMessage> m_pending_data_messages;
    mutable atl::Vector<NodeInfoMessage> m_pending_node_info_messages;
    mutable atl::Vector<SetParamMessage> m_pending_set_param_messages;
    mutable atl::Vector<TapMessage> m_pending_tap_messages;
};

} // namespace ADI::dxrt::mocks
