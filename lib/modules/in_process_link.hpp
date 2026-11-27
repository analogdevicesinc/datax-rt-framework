/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/atl.hpp"
#include "atl/map.hpp"
#include "atl/queue.hpp"
#include "atl/set.hpp"
#include "core/buffer.hpp"
#include "core/message_link.hpp"
#include "core/mutex.hpp"

namespace ADI::dxrt {

struct OwnedDataMessage
{
    HostId source_host{};
    HostId dest_host{};
    ChainSegmentId dest_segment{};
    BufferConfig buffer_config{};
    atl::Option<Buffer> data{};
};

class InProcessLink final : public MessageLink
{
public:
    class Bus
    {
        friend class InProcessLink;

    public:
        Bus() = default;

    private:
        bool register_host(HostId host_id);
        void unregister_host(HostId host_id);
        [[nodiscard]] bool is_registered(HostId host_id) const;

        void push_control(HostId dest, const ControlMessage& msg);
        void push_data(HostId dest, OwnedDataMessage msg);
        void push_node_info(HostId dest, const NodeInfoMessage& msg);
        void push_set_param(HostId dest, const SetParamMessage& msg);
        void push_tap(HostId dest, const TapMessage& msg);

        atl::Queue<ControlMessage> pop_all_control(HostId host_id);
        atl::Queue<OwnedDataMessage> pop_all_data(HostId host_id);
        atl::Queue<NodeInfoMessage> pop_all_node_info(HostId host_id);
        atl::Queue<SetParamMessage> pop_all_set_param(HostId host_id);
        atl::Queue<TapMessage> pop_all_tap(HostId host_id);

        Mutex<atl::Set<HostId>> m_registered_hosts{};
        Mutex<atl::Map<HostId, atl::Queue<ControlMessage>>> m_control_messages{};
        Mutex<atl::Map<HostId, atl::Queue<OwnedDataMessage>>> m_data_messages{};
        Mutex<atl::Map<HostId, atl::Queue<NodeInfoMessage>>> m_node_info_messages{};
        Mutex<atl::Map<HostId, atl::Queue<SetParamMessage>>> m_set_param_messages{};
        Mutex<atl::Map<HostId, atl::Queue<TapMessage>>> m_tap_messages{};
    };

    InProcessLink(HostId host_id, atl::RcPtr<Bus> bus);
    ~InProcessLink() override;

    InProcessLink(const InProcessLink&) = delete;
    InProcessLink& operator=(const InProcessLink&) = delete;
    InProcessLink(InProcessLink&&) = delete;
    InProcessLink& operator=(InProcessLink&&) = delete;

    [[nodiscard]] HostId get_host_id() const override;
    bool connect(atl::Span<const HostId> hosts_to_connect) override;

    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const ControlMessage& msg) const override;
    bool send(const DataMessage& msg) const override;
    bool send(const NodeInfoMessage& msg) const override;
    bool send(const SetParamMessage& msg) const override;
    bool send(const TapMessage& msg) const override;
    // NOLINTEND(modernize-use-nodiscard)

    void set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline) override;
    void poll() const override;

private:
    HostId m_host_id{};
    atl::Set<HostId> m_hosts;
    atl::RcPtr<Bus> m_bus;
    bool m_connected{false};
    HostMessageHandler* m_host_listener{nullptr};
    PipelineMessageHandler* m_pipeline_listener{nullptr};
};

} // namespace ADI::dxrt
