/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/chain_segment.hpp"

#include "core/logging.hpp"
#include "modules/profiling/profiling.hpp"

DXRT_LOG_MODULE_REGISTER(chain_seg, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

static const char* state_name(SegmentState state)
{
    switch (state) {
        case SegmentState::LOADED: return "LOADED";
        case SegmentState::IDLE: return "IDLE";
        case SegmentState::PAUSED: return "PAUSED";
        case SegmentState::RUNNING: return "RUNNING";
    }
    return "?";
}

static void warn_unconsumed_params(const Node& node, const ParameterValues& supplied)
{
    const auto declared = node.get_params();

    for (const auto& param : supplied) {
        bool found = false;
        for (const auto& decl : declared) {
            if (decl.name == atl::StringView(param.name)) {
                found = true;
                break;
            }
        }
        if (!found) {
            DXRT_LOG_WRN(
                "node %s (id=%u) does not declare parameter '%s' -- ignored",
                node.get_name().c_str(),
                static_cast<unsigned>(node.get_id()),
                param.name.c_str()
            );
        }
    }
}

atl::UniquePtr<ChainSegment> ChainSegment::create(
    const ChainSegmentDefinition& def,
    const NodeFactory& factory,
    atl::String host_name,
    atl::RcPtr<MessageLink> link
)
{
    atl::UniquePtr<ChainSegment> segment(
        new ChainSegment(def, atl::move(host_name), atl::move(link))
    );

    for (const auto& node_def : def.nodes) {
        auto node = factory.create(node_def.id);

        if (node == nullptr) {
            DXRT_LOG_ERR(
                "[C%u/%s/S%u] Failed to create node %u for host %u",
                def.id.chain,
                segment->m_host_name.c_str(),
                def.id.occurrence,
                node_def.id,
                node_def.host
            );
            return nullptr;
        }

        segment->m_nodes.push_back(atl::move(node));
        segment->m_node_params.push_back(node_def.parameters);
    }

    if (segment->m_nodes.empty()) {
        DXRT_LOG_ERR(
            "[C%u/%s/S%u] ChainSegment has no nodes: creation failed",
            def.id.chain,
            segment->m_host_name.c_str(),
            def.id.occurrence
        );
        return nullptr;
    }

    DXRT_LOG_INF(
        "[C%u/%s/S%u] LOADED with %zu nodes",
        def.id.chain,
        segment->m_host_name.c_str(),
        def.id.occurrence,
        segment->m_nodes.size()
    );

    // m_state default-initializes to LOADED — no explicit set needed.
    return segment;
}

ChainSegment::ChainSegment(
    const ChainSegmentDefinition& def,
    atl::String host_name,
    atl::RcPtr<MessageLink> link
) :
    m_host_name(atl::move(host_name)),
    m_id(def.id),
    m_upstream(def.upstream),
    m_downstream(def.downstream),
    m_link(atl::move(link))
{
#ifdef DXRT_PROFILING_ENABLED
    snprintf(
        m_poll_trace_name,
        sizeof(m_poll_trace_name),
        "poll:C%u.S%u",
        static_cast<unsigned>(m_id.chain),
        static_cast<unsigned>(m_id.occurrence)
    );
#endif
}

bool ChainSegment::has_node(NodeId node_id) const
{
    for (const auto& node : m_nodes) {
        if (node->get_id() == node_id) {
            return true;
        }
    }
    return false;
}

atl::Vector<NodeInfo> ChainSegment::node_info() const
{
    return *m_node_info.lock();
}

void ChainSegment::post(SegmentCommand command) const
{
    m_inbox.push(atl::move(command));
    notify();
}

void ChainSegment::deliver(const BufferConfig& config, uint8_t* data, Buffer* swap_source) const
{
    m_input.deliver(config, data, swap_source);
    notify();
}

void ChainSegment::notify() const
{
    if (m_notifier != nullptr) {
        m_notifier->notify();
    }
}

void ChainSegment::apply_commands()
{
    // Only the last Configure tells a stale pending block: the block for a
    // later Configure may already be there when an earlier one is applied, or
    // arrive with that Configure while this batch is applied.
    const uint32_t delivered_by = m_input.delivered();
    atl::Option<BufferConfig> last_config = atl::None;
    m_inbox.drain([&](SegmentCommand&& command) {
        if (command.kind == SegmentCommand::Kind::Configure) {
            last_config = atl::Some(command.config);
        }
        apply(command);
    });
    if (last_config.is_some()) {
        m_input.drop_unless(last_config.get_unsafe(), delivered_by);
    }
}

void ChainSegment::apply(const SegmentCommand& command)
{
    switch (command.kind) {
        case SegmentCommand::Kind::ConfigureAndIdle: configure_and_idle(); break;
        case SegmentCommand::Kind::Configure: reconfigure_keeping_state(command.config); break;
        case SegmentCommand::Kind::Start: start(); break;
        case SegmentCommand::Kind::Stop: stop(); break;
        case SegmentCommand::Kind::Pause: pause(); break;
        case SegmentCommand::Kind::Resume: resume(); break;
        case SegmentCommand::Kind::SetParam: set_node_param(command.node, command.param); break;
        case SegmentCommand::Kind::SetTap: set_tap(command.tap); break;
    }
}

void ChainSegment::configure_internal()
{
    RcBuffer current_input = m_input_buffer;

    for (size_t i = 0; i < m_nodes.size(); ++i) {
        if (!m_params_warned) {
            warn_unconsumed_params(*m_nodes[i], m_node_params[i]);
        }
        m_nodes[i]->configure(current_input, m_node_params[i]);
        DXRT_MEM_SNAPSHOT(m_nodes[i]->get_name().c_str());
        current_input = m_nodes[i]->get_output();
    }
    m_params_warned = true;

    send_tap_config();
    if (m_downstream.is_none()) {
        return;
    }
    auto output = exit_node().get_output();
    if (output == nullptr) {
        return;
    }
    send_data(m_downstream.get_unsafe(), output->get_cfg(), nullptr);
}

void ChainSegment::send_tap_config()
{
    if (m_tap.is_none()) {
        return;
    }
    const auto& tap = m_tap.get_unsafe();
    for (const auto& node : m_nodes) {
        if (node->get_id() != tap.node_id) {
            continue;
        }
        auto output = node->get_output();
        if (output != nullptr) {
            send_data(tap.segment, output->get_cfg(), nullptr);
        }
        return;
    }
}

void ChainSegment::configure_and_idle()
{
    configure_internal();
    set_state_logged(SegmentState::IDLE);
}

void ChainSegment::step_down_to_idle()
{
    pause();
    stop();
}

void ChainSegment::reconfigure(const BufferConfig& config)
{
    // Configuration is only valid at IDLE.
    step_down_to_idle();

    if (m_input_buffer == nullptr) { // NOLINT(bugprone-branch-clone)
        m_input_buffer = atl::make_rc<Buffer>(config);
    } else if (m_input_buffer->get_cfg() != config) {
        m_input_buffer->realloc(config);
        m_input_buffer->mark_empty(); // a block taken under the old config is stale
    }

    configure_internal();

    if (state() == SegmentState::LOADED) {
        set_state_logged(SegmentState::IDLE);
    } else {
        refresh_node_info();
    }
}

void ChainSegment::reconfigure_keeping_state(const BufferConfig& config)
{
    const SegmentState prior = state();
    reconfigure(config);
    drive_to(prior);
}

void ChainSegment::drive_to(SegmentState target)
{
    if (state() == SegmentState::IDLE
        && (target == SegmentState::PAUSED || target == SegmentState::RUNNING)) {
        start();
    }
    if (state() == SegmentState::PAUSED && target == SegmentState::RUNNING) {
        resume();
    }
}

void ChainSegment::set_state_logged(SegmentState new_state)
{
    if (new_state == SegmentState::IDLE) {
        refresh_node_info();
    }
    m_state.store(new_state);
    DXRT_LOG_INF(
        "[C%u/%s/S%u] %s", m_id.chain, m_host_name.c_str(), m_id.occurrence, state_name(new_state)
    );
}

void ChainSegment::start()
{
    if (state() == SegmentState::IDLE) {
        for (auto& node : m_nodes) {
            node->start();
        }
        set_state_logged(SegmentState::PAUSED);
    }
}

void ChainSegment::stop()
{
    const SegmentState current = state();
    if (current == SegmentState::PAUSED || current == SegmentState::RUNNING) {
        for (auto& node : m_nodes) {
            node->stop();
        }
        set_state_logged(SegmentState::IDLE);
    }
}

void ChainSegment::pause()
{
    if (state() == SegmentState::RUNNING) {
        for (auto& node : m_nodes) {
            node->pause();
        }
        set_state_logged(SegmentState::PAUSED);
    }
}

void ChainSegment::resume()
{
    if (state() == SegmentState::PAUSED) {
        for (auto& node : m_nodes) {
            node->resume();
        }
        set_state_logged(SegmentState::RUNNING);
    }
}

void ChainSegment::take_input()
{
    const auto config = m_input.pending_config();
    if (config.is_none()) {
        return;
    }
    // A block carries its config, so one that differs counts as a Configure.
    const BufferConfig& cfg = config.get_unsafe();
    if (m_input_buffer == nullptr || m_input_buffer->get_cfg() != cfg) {
        reconfigure_keeping_state(cfg);
    }
    // Leaves the block pending while the entry node still holds the previous one.
    m_input.take(*m_input_buffer);
}

void ChainSegment::poll()
{
    apply_commands();
    take_input();
    if (state() != SegmentState::RUNNING) {
        return;
    }

    DXRT_TRACE_SEGMENT(m_poll_trace_name);

    for (auto& node : m_nodes) {
        DXRT_TRACE_SCOPE_CSTR(node->get_name().c_str());
        node->poll();

        // Send tap data if this node is being tapped
        const bool is_tapped =
            m_tap.map(
                     [&](const TapConfig& tap) { return tap.node_id == node->get_id(); }
            ).get_or(false);
        if (is_tapped) {
            const auto& tap = m_tap.get_unsafe();
            auto output = node->get_output();
            if (output != nullptr && output->is_filled()) {
                send_data(tap.segment, output->get_cfg(), output->data());
            }
        }
    }

    if (m_downstream.is_some()) {
        auto node_output = exit_node().get_output();
        if (node_output != nullptr && node_output->is_filled()) {
            send_data(
                m_downstream.get_unsafe(),
                node_output->get_cfg(),
                node_output->data(),
                node_output.get()
            );
            node_output->mark_empty();
        }
    }
}

void ChainSegment::send_data(
    ChainSegmentId endpoint,
    const BufferConfig& config,
    uint8_t* data,
    Buffer* swap_source
)
{
    DXRT_TRACE_SCOPE_CSTR("cs:send_data");
    m_link->send(
        DataMessage{
            .source_host = m_id.host,
            .dest_host = endpoint.host,
            .dest_segment = endpoint,
            .buffer_config = config,
            .data = data,
            .swap_source = swap_source
        }
    );
}

void ChainSegment::refresh_node_info()
{
    *m_node_info.lock() = collect_node_info();
}

atl::Vector<NodeInfo> ChainSegment::collect_node_info() const
{
    atl::Vector<NodeInfo> result;
    for (const auto& node : m_nodes) {
        NodeInfo info{.node_id = node->get_id(), .node_name = node->get_name()};
        for (const auto& dp : node->get_params()) {
            ParamInfo pi{.name = atl::String(dp.name)};
            if (dp.shared == DynamicParameterType::PerChannel) {
                auto output = node->get_output();
                uint32_t ch_count = output ? output->get_cfg().channels_count : 1;
                for (uint32_t ch = 0; ch < ch_count; ++ch) {
                    pi.values.push_back(node->get_param(dp.name, static_cast<ChannelIndex>(ch)));
                }
            } else {
                pi.values.push_back(node->get_param(dp.name, 0));
            }
            info.params.push_back(atl::move(pi));
        }
        result.push_back(atl::move(info));
    }
    return result;
}

void ChainSegment::set_node_param(NodeId node_id, const ParameterValue& param)
{
    for (size_t i = 0; i < m_nodes.size(); ++i) {
        if (m_nodes[i]->get_id() != node_id) {
            continue;
        }
        m_nodes[i]->set_param(param.name, param.value, param.channel);
        if (state() == SegmentState::IDLE) {
            refresh_node_info();
        }
        // Keep it for the next configure(), which would otherwise revert it.
        // Appended, so it replays after the params it was set after. A value
        // for every channel replaces the per-channel ones.
        m_node_params[i].retain([&](const ParameterValue& stored) {
            return stored.name != param.name
                || (param.channel.is_some() && stored.channel != param.channel);
        });
        m_node_params[i].push_back(param);
        return;
    }
}

void ChainSegment::set_tap(atl::Option<TapConfig> tap_config)
{
    m_tap = tap_config;
    send_tap_config(); // configures the tap segment for the tapped output

    if (tap_config.is_some()) {
        const auto& tap = tap_config.get_unsafe();
        DXRT_LOG_INF(
            "[C%u/%s/S%u] Tap set: node_id %u -> [C%u/H%u/S%u]",
            m_id.chain,
            m_host_name.c_str(),
            m_id.occurrence,
            tap.node_id,
            tap.segment.chain,
            tap.segment.host,
            tap.segment.occurrence
        );
    } else {
        DXRT_LOG_INF("[C%u/%s/S%u] Tap cleared", m_id.chain, m_host_name.c_str(), m_id.occurrence);
    }
}

} // namespace ADI::dxrt