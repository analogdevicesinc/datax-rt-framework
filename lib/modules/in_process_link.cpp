/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/in_process_link.hpp"

#include "atl/utility.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(in_process_link, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

// Bus implementation

bool InProcessLink::Bus::register_host(HostId host_id)
{
    auto guard = m_registered_hosts.lock();
    if (guard->contains(host_id)) {
        return false;
    }
    guard->insert(host_id);
    return true;
}

void InProcessLink::Bus::unregister_host(HostId host_id)
{
    m_registered_hosts.lock()->erase(host_id);
    m_control_messages.lock()->erase(host_id);
    m_data_messages.lock()->erase(host_id);
    m_node_info_messages.lock()->erase(host_id);
    m_set_param_messages.lock()->erase(host_id);
    m_tap_messages.lock()->erase(host_id);
}

bool InProcessLink::Bus::is_registered(HostId host_id) const
{
    return m_registered_hosts.lock()->contains(host_id);
}

void InProcessLink::Bus::push_control(HostId dest, const ControlMessage& msg)
{
    (*m_control_messages.lock())[dest].push(msg);
}

void InProcessLink::Bus::push_data(HostId dest, OwnedDataMessage msg)
{
    (*m_data_messages.lock())[dest].push(atl::move(msg));
}

void InProcessLink::Bus::push_node_info(HostId dest, const NodeInfoMessage& msg)
{
    (*m_node_info_messages.lock())[dest].push(msg);
}

void InProcessLink::Bus::push_set_param(HostId dest, const SetParamMessage& msg)
{
    (*m_set_param_messages.lock())[dest].push(msg);
}

void InProcessLink::Bus::push_tap(HostId dest, const TapMessage& msg)
{
    (*m_tap_messages.lock())[dest].push(msg);
}

atl::Queue<ControlMessage> InProcessLink::Bus::pop_all_control(HostId host_id)
{
    return atl::move((*m_control_messages.lock())[host_id]);
}

atl::Queue<OwnedDataMessage> InProcessLink::Bus::pop_all_data(HostId host_id)
{
    return atl::move((*m_data_messages.lock())[host_id]);
}

atl::Queue<NodeInfoMessage> InProcessLink::Bus::pop_all_node_info(HostId host_id)
{
    return atl::move((*m_node_info_messages.lock())[host_id]);
}

atl::Queue<SetParamMessage> InProcessLink::Bus::pop_all_set_param(HostId host_id)
{
    return atl::move((*m_set_param_messages.lock())[host_id]);
}

atl::Queue<TapMessage> InProcessLink::Bus::pop_all_tap(HostId host_id)
{
    return atl::move((*m_tap_messages.lock())[host_id]);
}

// InProcessLink implementation

InProcessLink::InProcessLink(HostId host_id, atl::RcPtr<Bus> bus) :
    m_host_id(host_id),
    m_bus(atl::move(bus))
{
}

InProcessLink::~InProcessLink()
{
    if (m_connected && m_bus) {
        m_bus->unregister_host(m_host_id);
    }
}

HostId InProcessLink::get_host_id() const
{
    return m_host_id;
}

bool InProcessLink::connect(atl::Span<const HostId> hosts_to_connect)
{
    if (m_connected) {
        DXRT_LOG_WRN("already connected");
        return false;
    }

    for (auto host : hosts_to_connect) {
        m_hosts.insert(host);
    }

    if (!m_bus->register_host(m_host_id)) {
        DXRT_LOG_WRN("host %u already registered on bus", m_host_id);
        return false;
    }

    m_connected = true;
    return true;
}

bool InProcessLink::send(const ControlMessage& msg) const
{
    if (!m_connected) {
        DXRT_LOG_WRN("not connected");
        return false;
    }

    if (msg.dest_host.is_none()) {
        for (HostId host : m_hosts) {
            m_bus->push_control(host, msg);
        }
        return true;
    }

    HostId dest = msg.dest_host.get_unsafe();
    if (!m_bus->is_registered(dest)) {
        DXRT_LOG_WRN("destination host %u not registered", dest);
    }
    m_bus->push_control(dest, msg);
    return true;
}

bool InProcessLink::send(const DataMessage& msg) const
{
    if (!m_connected) {
        DXRT_LOG_WRN("not connected");
        return false;
    }

    size_t data_size = msg.buffer_config.total_size();

    OwnedDataMessage owned;
    owned.source_host = msg.source_host;
    owned.dest_host = msg.dest_host;
    owned.dest_segment = msg.dest_segment;
    owned.buffer_config = msg.buffer_config;
    if (msg.data != nullptr && data_size > 0) {
        if (msg.swap_source != nullptr) {
            Buffer replacement(msg.buffer_config);
            if (msg.swap_source->swap(replacement)) {
                owned.data = atl::Some(atl::move(replacement));
            } else {
                Buffer src(msg.swap_source->data(), msg.buffer_config);
                replacement.fill_from(src);
                owned.data = atl::Some(atl::move(replacement));
            }
        } else {
            Buffer copy(msg.buffer_config);
            Buffer src(msg.data, msg.buffer_config);
            copy.fill_from(src);
            owned.data = atl::Some(atl::move(copy));
        }
    }

    if (!m_bus->is_registered(msg.dest_host)) {
        DXRT_LOG_WRN("destination host %u not registered", msg.dest_host);
    }
    m_bus->push_data(msg.dest_host, atl::move(owned));

    if (msg.source_host != msg.dest_host) {
        DXRT_LOG_DBG(
            "[DATA] Host %u -> Host %u (segment %u), %zu bytes",
            msg.source_host,
            msg.dest_host,
            msg.dest_segment,
            data_size
        );
    }
    return true;
}

bool InProcessLink::send(const NodeInfoMessage& msg) const
{
    if (!m_connected) {
        DXRT_LOG_WRN("not connected");
        return false;
    }

    m_bus->push_node_info(msg.source_host, msg);
    return true;
}

bool InProcessLink::send(const SetParamMessage& msg) const
{
    if (!m_connected) {
        DXRT_LOG_WRN("not connected");
        return false;
    }

    if (!m_bus->is_registered(msg.dest_host)) {
        DXRT_LOG_WRN("destination host %u not registered", msg.dest_host);
    }
    m_bus->push_set_param(msg.dest_host, msg);
    return true;
}

bool InProcessLink::send(const TapMessage& msg) const
{
    if (!m_connected) {
        DXRT_LOG_WRN("not connected");
        return false;
    }

    if (!m_bus->is_registered(msg.dest_host)) {
        DXRT_LOG_WRN("destination host %u not registered", msg.dest_host);
    }
    m_bus->push_tap(msg.dest_host, msg);
    return true;
}

void InProcessLink::set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline)
{
    m_host_listener = host;
    m_pipeline_listener = pipeline;
}

void InProcessLink::poll() const
{
    if (!m_connected) {
        return;
    }

    atl::Queue<ControlMessage> ctrl_msgs = m_bus->pop_all_control(m_host_id);
    while (auto msg = ctrl_msgs.pop()) {
        if (m_host_listener) {
            m_host_listener->on_control_message(msg.get_unsafe());
        }
    }

    atl::Queue<OwnedDataMessage> data_msgs = m_bus->pop_all_data(m_host_id);
    while (auto owned_opt = data_msgs.pop()) {
        auto& owned = owned_opt.get_unsafe();
        Buffer* buf_ptr = owned.data.is_some() ? &owned.data.get_unsafe() : nullptr;
        DataMessage view{
            .source_host = owned.source_host,
            .dest_host = owned.dest_host,
            .dest_segment = owned.dest_segment,
            .buffer_config = owned.buffer_config,
            .data = buf_ptr != nullptr ? buf_ptr->data() : nullptr,
            .swap_source = buf_ptr
        };
        if (m_host_listener) {
            m_host_listener->on_data_message(view);
        }
    }

    atl::Queue<NodeInfoMessage> node_info_msgs = m_bus->pop_all_node_info(m_host_id);
    while (auto msg = node_info_msgs.pop()) {
        if (m_pipeline_listener) {
            m_pipeline_listener->on_node_info(msg.get_unsafe());
        }
    }

    atl::Queue<SetParamMessage> set_param_msgs = m_bus->pop_all_set_param(m_host_id);
    while (auto msg = set_param_msgs.pop()) {
        if (m_host_listener) {
            m_host_listener->on_set_param_message(msg.get_unsafe());
        }
    }

    atl::Queue<TapMessage> tap_msgs = m_bus->pop_all_tap(m_host_id);
    while (auto msg = tap_msgs.pop()) {
        if (m_host_listener) {
            m_host_listener->on_tap_message(msg.get_unsafe());
        }
    }
}

} // namespace ADI::dxrt
