/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/message_router.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(message_router, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

template<Routable M>
bool MessageRouter::route_unicast(const M& msg) const
{
    if (msg.dest_host == m_host_id) {
        if (m_host_listener != nullptr) {
            detail::deliver_local(m_host_listener, msg);
        }
        return true;
    }
    auto it = m_route_map.find(msg.dest_host);
    if (it == m_route_map.end()) {
        DXRT_LOG_ERR("route_unicast: no route to host %d", msg.dest_host);
        return false;
    }
    return it->second->send(msg);
}

bool MessageRouter::route_node_info(const NodeInfoMessage& msg) const
{
    if (m_pipeline_listener != nullptr) {
        m_pipeline_listener->on_node_info(msg);
        return true;
    }
    auto it = m_route_map.find(m_manager_host);
    if (it == m_route_map.end()) {
        DXRT_LOG_WRN("route_node_info: no route to manager host %d", m_manager_host);
        return false;
    }
    return it->second->send(msg);
}

MessageRouter::MessageRouter(
    HostId host_id,
    atl::Span<const LinkRoute> routes,
    atl::Span<const TopologyEdge> topology,
    HostId manager_host
) :
    m_host_id(host_id),
    m_manager_host(manager_host)
{
    build_routing_table(routes, topology);
}

void MessageRouter::build_routing_table(
    atl::Span<const LinkRoute> routes,
    atl::Span<const TopologyEdge> topology
)
{
    MessageLink* derive_link = nullptr;
    size_t derive_index = 0;

    for (size_t i = 0; i < routes.size(); ++i) {
        const auto& route = routes[i];
        RouteEntry entry;
        entry.link = route.link;
        route.link.get()->set_listener(this, this);

        if (!route.peers.empty()) {
            MessageLink* raw = route.link.get();
            for (const auto& host : route.peers) {
                entry.direct_peers.push_back(host);
                m_route_map.insert(host, raw);
                m_direct_peers.push_back(host);
            }
        } else {
            if (derive_link == nullptr) {
                derive_link = route.link.get();
                derive_index = i;
            }
        }

        m_routes.push_back(atl::move(entry));
    }

    struct BfsEntry
    {
        HostId host;
        MessageLink* link;
        bool is_direct;
    };

    atl::Vector<BfsEntry> queue;
    atl::Map<HostId, bool> visited;
    visited.insert(m_host_id, true);

    if (derive_link != nullptr) {
        queue.push_back({.host = m_host_id, .link = derive_link, .is_direct = true});
    }

    for (const auto& entry : m_route_map) {
        visited.insert(entry.first, true);
        queue.push_back({.host = entry.first, .link = entry.second, .is_direct = false});
    }

    size_t front = 0;
    while (front < queue.size()) {
        auto current = queue[front++];

        for (const auto& link : topology) {
            HostId neighbor{};
            if (link.first == current.host && !visited.contains(link.second)) {
                neighbor = link.second;
            } else if (link.second == current.host && !visited.contains(link.first)) {
                neighbor = link.first;
            } else {
                continue;
            }

            visited.insert(neighbor, true);
            m_route_map.insert(neighbor, current.link);

            if (current.is_direct) {
                m_routes[derive_index].direct_peers.push_back(neighbor);
                m_direct_peers.push_back(neighbor);
            }

            queue.push_back({.host = neighbor, .link = current.link, .is_direct = false});
        }
    }
}

HostId MessageRouter::get_host_id() const
{
    return m_host_id;
}

bool MessageRouter::connect(atl::Span<const HostId> hosts_to_connect)
{
    for (const auto& host : hosts_to_connect) {
        if (m_route_map.find(host) == m_route_map.end()) {
            DXRT_LOG_ERR("connect: host %d is not routable", host);
            return false;
        }
    }

    for (auto& entry : m_routes) {
        if (entry.direct_peers.empty()) {
            continue;
        }
        atl::Span<const HostId> span(entry.direct_peers.data(), entry.direct_peers.size());
        m_polling_link = entry.link.get();
        if (!entry.link->connect(span)) {
            DXRT_LOG_ERR("connect: child link failed for host %d", entry.direct_peers[0]);
            m_polling_link = nullptr;
            return false;
        }
    }
    m_polling_link = nullptr;
    return true;
}

bool MessageRouter::send(const DataMessage& msg) const
{
    return route_unicast(msg);
}

bool MessageRouter::send(const ControlMessage& msg) const
{
    if (msg.dest_host.is_some()) {
        auto it = m_route_map.find(msg.dest_host.get_unsafe());
        if (it == m_route_map.end()) {
            DXRT_LOG_ERR("send(control): no route to host %d", msg.dest_host.get_unsafe());
            return false;
        }
        return it->second->send(msg);
    }

    // Broadcast: deliver locally first
    if (m_host_listener != nullptr) {
        m_host_listener->on_control_message(msg);
    }

    // Send unicast copies to direct peers only — relay hosts propagate further
    for (const auto& peer : m_direct_peers) {
        auto it = m_route_map.find(peer);
        if (it != m_route_map.end()) {
            ControlMessage unicast = msg;
            unicast.dest_host = atl::Some(peer);
            it->second->send(unicast);
        }
    }
    return true;
}

bool MessageRouter::send(const NodeInfoMessage& msg) const
{
    return route_node_info(msg);
}

bool MessageRouter::send(const SetParamMessage& msg) const
{
    return route_unicast(msg);
}

bool MessageRouter::send(const TapMessage& msg) const
{
    return route_unicast(msg);
}

void MessageRouter::set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline)
{
    m_host_listener = host;
    m_pipeline_listener = pipeline;
}

void MessageRouter::poll() const
{
    for (const auto& entry : m_routes) {
        m_polling_link = entry.link.get();
        entry.link->poll();
    }
    m_polling_link = nullptr;
}

// HostMessageHandler proxy — route-or-deliver logic
void MessageRouter::on_control_message(const ControlMessage& msg) const
{
    if (msg.dest_host.is_none() || msg.dest_host.get_unsafe() == m_host_id) {
        if (m_host_listener != nullptr) {
            m_host_listener->on_control_message(msg);
        }
        for (const auto& peer : m_direct_peers) {
            auto it = m_route_map.find(peer);
            if (it == m_route_map.end() || it->second == m_polling_link) {
                continue;
            }
            ControlMessage fwd = msg;
            fwd.dest_host = atl::Some(peer);
            it->second->send(fwd);
        }
        return;
    }

    auto it = m_route_map.find(msg.dest_host.get_unsafe());
    if (it != m_route_map.end()) {
        it->second->send(msg);
    } else {
        DXRT_LOG_WRN("Unroutable relay: control message to host %d", msg.dest_host.get_unsafe());
    }
}

void MessageRouter::on_data_message(const DataMessage& msg) const
{
    route_unicast(msg);
}

void MessageRouter::on_set_param_message(const SetParamMessage& msg) const
{
    route_unicast(msg);
}

void MessageRouter::on_tap_message(const TapMessage& msg) const
{
    route_unicast(msg);
}

void MessageRouter::on_node_info(const NodeInfoMessage& msg) const
{
    route_node_info(msg);
}

} // namespace ADI::dxrt
