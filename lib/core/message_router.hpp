/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/map.hpp"
#include "atl/memory.hpp"
#include "atl/span.hpp"
#include "atl/vector.hpp"
#include "core/message_link.hpp"

namespace ADI::dxrt {

struct LinkRoute
{
    atl::RcPtr<MessageLink> link;
    atl::Vector<HostId> peers;
};

class MessageRouter : public MessageLink,
                      private HostMessageHandler,
                      private PipelineMessageHandler
{
public:
    MessageRouter(
        HostId host_id,
        atl::Span<const LinkRoute> routes,
        atl::Span<const TopologyEdge> topology = {},
        HostId manager_host = {}
    );

    [[nodiscard]] HostId get_host_id() const override;
    bool connect(atl::Span<const HostId> hosts_to_connect) override;
    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const DataMessage& msg) const override;
    bool send(const ControlMessage& msg) const override;
    bool send(const NodeInfoMessage& msg) const override;
    bool send(const SetParamMessage& msg) const override;
    bool send(const TapMessage& msg) const override;
    // NOLINTEND(modernize-use-nodiscard)
    void
    set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline = nullptr) override;
    void poll() const override;

private:
    void on_control_message(const ControlMessage& msg) const override;
    void on_data_message(const DataMessage& msg) const override;
    void on_set_param_message(const SetParamMessage& msg) const override;
    void on_tap_message(const TapMessage& msg) const override;

    void on_node_info(const NodeInfoMessage& msg) const override;

    template<Routable M>
    bool route_unicast(const M& msg) const;

    bool route_node_info(const NodeInfoMessage& msg) const;

    void
    build_routing_table(atl::Span<const LinkRoute> routes, atl::Span<const TopologyEdge> topology);

    struct RouteEntry
    {
        atl::RcPtr<MessageLink> link;
        atl::Vector<HostId> direct_peers;
    };

    HostId m_host_id;
    HostId m_manager_host{};
    atl::Vector<RouteEntry> m_routes;
    atl::Map<HostId, MessageLink*> m_route_map;
    atl::Vector<HostId> m_direct_peers;
    HostMessageHandler* m_host_listener{nullptr};
    PipelineMessageHandler* m_pipeline_listener{nullptr};
    mutable MessageLink* m_polling_link{nullptr};
};

} // namespace ADI::dxrt
