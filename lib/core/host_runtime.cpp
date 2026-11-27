/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/host_runtime.hpp"

#include "atl/algorithm.hpp"
#include "core/logging.hpp"
#include "modules/profiling/profiling.hpp"

DXRT_LOG_MODULE_REGISTER(host_runtime, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

HostRuntime::HostRuntime(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link,
    atl::RcPtr<TaskExecutor> executor
) :
    m_host_id(link->get_host_id()),
    m_host_name(pipeline.get_host_name(m_host_id)),
    m_factory(atl::move(factory)),
    m_link(atl::move(link)),
    m_executor(atl::move(executor)),
    m_segment_definitions(build_segment_definitions(pipeline, m_host_id))
{
    for (const auto& [segment_id, def] : m_segment_definitions) {
        m_local_chains.insert(def.id.chain);
    }
    validate_factory();
}

HostRuntime::~HostRuntime()
{
    // First: until stopped, segment threads may reach the listener via send().
    unload_segments(atl::None);
    m_link->set_listener(nullptr, nullptr);
    DXRT_LOG_DBG("[%s] destroyed", m_host_name.c_str());
}

bool HostRuntime::chain_matches(atl::Option<ChainId> filter, const ChainSegment& seg)
{
    return filter.is_none() || seg.chain_id() == filter.get_unsafe();
}

template<typename F>
void HostRuntime::for_each_segment(atl::Option<ChainId> chain_id, F&& action) const
{
    auto guard = m_segment_entry.lock();
    for (auto& [key, entry] : *guard) {
        if (chain_matches(chain_id, *entry.segment)) {
            action(entry);
        }
    }
}

void HostRuntime::unload_segments(atl::Option<ChainId> chain_id)
{
    // Out of the map first, so no message callback reaches them any more.
    atl::Vector<SegmentEntry> removed;
    {
        auto guard = m_segment_entry.lock();
        atl::Vector<ChainSegmentId> segment_ids;
        for (auto& [segment_id, entry] : *guard) {
            if (chain_matches(chain_id, *entry.segment)) {
                segment_ids.push_back(segment_id);
            }
        }
        for (const auto& segment_id : segment_ids) {
            removed.push_back(atl::move(guard->find(segment_id)->second));
            guard->erase(segment_id);
        }
    }

    // Outside the map lock: a task being stopped may be waiting on it.
    for (const auto& entry : removed) {
        m_executor->stop(entry.task_id);
    }
    // Stopped, so this thread owns them. Commands not applied yet are dropped.
    for (auto& entry : removed) {
        entry.segment->step_down_to_idle();
    }
    removed.clear();

    // Last: until their senders stopped, a config for one of these segments
    // could still be stashed.
    auto stash = m_stash.lock();
    atl::Vector<ChainSegmentId> stale;
    for (const auto& [segment_id, commands] : stash->commands) {
        if (chain_id.is_none() || segment_id.chain == chain_id.get_unsafe()) {
            stale.push_back(segment_id);
        }
    }
    for (const auto& segment_id : stale) {
        stash->commands.erase(segment_id);
    }

    if (chain_id.is_none()) {
        m_shutdown_requested.test_and_set();
    }
}

void HostRuntime::on_control_message(const ControlMessage& msg) const
{
    if (msg.command == ControlCommand::LOAD) {
        count_queued_loads(msg.chain_id, /*queued=*/true);
    }
    m_commands.push(msg);
}

void HostRuntime::count_queued_loads(atl::Option<ChainId> chain_id, bool queued) const
{
    auto stash = m_stash.lock();
    for (const ChainId local_chain : m_local_chains) {
        if (chain_id.is_some() && local_chain != chain_id.get_unsafe()) {
            continue;
        }
        uint32_t& count = stash->queued_loads[local_chain];
        if (queued) {
            ++count;
        } else if (count > 0) {
            --count;
        }
    }
}

void HostRuntime::materialize_segments(atl::Option<ChainId> chain_id)
{
    for (const auto& [segment_id, def] : m_segment_definitions) {
        if (chain_id.is_some() && def.id.chain != chain_id.get_unsafe()) {
            continue;
        }
        // Only this thread adds or removes segments, so the answer holds.
        if (m_segment_entry.lock()->contains(segment_id)) {
            continue;
        }

        auto segment = ChainSegment::create(def, m_factory, m_host_name, m_link);
        if (segment == nullptr) {
            DXRT_LOG_ERR(
                "[%s] Failed to create segment (chain=%u, host=%u, occ=%u)",
                m_host_name.c_str(),
                static_cast<unsigned>(segment_id.chain),
                static_cast<unsigned>(segment_id.host),
                static_cast<unsigned>(segment_id.occurrence)
            );
            break;
        }

        SegmentEntry entry(atl::move(segment));
        entry.task_id = spawn_poll_task(*entry.segment);

        // Whatever arrived before this LOAD ran goes first in the inbox. Under
        // the map lock, so nothing is stashed between the drain and the insert.
        auto guard = m_segment_entry.lock();
        auto stash = m_stash.lock();
        auto stash_it = stash->commands.find(segment_id);
        if (stash_it != stash->commands.end()) {
            for (auto& command : stash_it->second) {
                entry.segment->post(atl::move(command));
            }
            stash->commands.erase(segment_id);
        }
        guard->emplace(segment_id, atl::move(entry));
    }
}

TaskExecutor::TaskId HostRuntime::spawn_poll_task(ChainSegment& segment) const
{
    // Outside the map lock: CooperativeExecutor polls under its task lock.
    ChainSegment* seg_ptr = &segment;
    const auto task = m_executor->submit([seg_ptr]() { seg_ptr->poll(); });
    segment.set_notifier(task.notifier);
    return task.id;
}

void HostRuntime::stash_config(const ChainSegmentId& segment_id, const BufferConfig& config) const
{
    auto stash = m_stash.lock();
    auto& commands = stash->commands[segment_id];
    for (auto& command : commands) {
        if (command.kind == SegmentCommand::Kind::Configure) {
            command.config = config;
            return;
        }
    }
    commands.push_back({.kind = SegmentCommand::Kind::Configure, .config = config});
}

bool HostRuntime::stash_until_load(const ChainSegmentId& segment_id, SegmentCommand&& command) const
{
    auto stash = m_stash.lock();
    auto count = stash->queued_loads.find(segment_id.chain);
    if (count == stash->queued_loads.end() || count->second == 0) {
        return false;
    }
    stash->commands[segment_id].push_back(atl::move(command));
    return true;
}

void HostRuntime::drive_head_segments_to_idle(atl::Option<ChainId> chain_id)
{
    for_each_segment(chain_id, [](SegmentEntry& entry) {
        if (!entry.segment->has_remote_input() && entry.segment->state() == SegmentState::LOADED) {
            entry.segment->post({.kind = SegmentCommand::Kind::ConfigureAndIdle});
        }
    });
}

bool HostRuntime::advance_active_command()
{
    auto active = m_commands.active();
    if (active.is_none()) {
        return false;
    }
    const auto& msg = active.get_unsafe();
    const SegmentState target = target_state_for(msg.command);
    const auto range = get_chain_state_range(msg.chain_id);
    // None means "not my chain", never "not yet materialized". A command is
    // done only once every segment has reached its target.
    const bool reached = range.is_some()
        && (steps_down(msg.command) ? range.get_unsafe().highest <= target
                                    : range.get_unsafe().lowest >= target);
    if (range.is_none() || reached) {
        m_commands.complete_active();
        return true;
    }
    return false;
}

bool HostRuntime::dispatch_next_command()
{
    auto msg = m_commands.dispatch_next();
    if (msg.is_none()) {
        return false;
    }
    execute_command(msg.get_unsafe());
    return true;
}

void HostRuntime::advance_commands()
{
    while (true) {
        flush_pending_node_info();

        if (m_commands.active().is_some()) {
            if (!advance_active_command()) {
                break;
            }
            continue;
        }

        if (!dispatch_next_command()) {
            break;
        }
    }
}

void HostRuntime::try_advance()
{
    advance_commands();
    m_executor->run_pending();
    // Pick up what run_pending() applied, so each step takes one call.
    advance_commands();
}

void HostRuntime::execute_command(const ControlMessage& msg)
{
    const auto post_all = [&](SegmentCommand::Kind kind) {
        for_each_segment(msg.chain_id, [kind](SegmentEntry& entry) {
            entry.segment->post({.kind = kind});
        });
    };
    switch (msg.command) {
        case ControlCommand::LOAD:
            materialize_segments(msg.chain_id);
            // Only now, so a param or tap arriving meanwhile is stashed or finds them.
            count_queued_loads(msg.chain_id, /*queued=*/false);
            drive_head_segments_to_idle(msg.chain_id);
            break;
        case ControlCommand::UNLOAD: unload_segments(msg.chain_id); break;
        case ControlCommand::START: post_all(SegmentCommand::Kind::Start); break;
        case ControlCommand::STOP: post_all(SegmentCommand::Kind::Stop); break;
        case ControlCommand::PAUSE: post_all(SegmentCommand::Kind::Pause); break;
        case ControlCommand::RESUME: post_all(SegmentCommand::Kind::Resume); break;
    }
}

void HostRuntime::on_data_message(const DataMessage& msg) const
{
    auto guard = m_segment_entry.lock();
    auto iter = guard->find(msg.dest_segment);
    if (iter == guard->end()) {
        // A config can overtake the LOAD that creates its segment; keep it
        // for materialize_segments(). Data for a missing segment is dropped.
        if (msg.data == nullptr
            && m_segment_definitions.find(msg.dest_segment) != m_segment_definitions.end()) {
            stash_config(msg.dest_segment, msg.buffer_config);
        }
        return;
    }
    const ChainSegment& seg = *iter->second.segment;
    if (msg.data == nullptr) {
        seg.post({.kind = SegmentCommand::Kind::Configure, .config = msg.buffer_config});
    } else {
        seg.deliver(msg.buffer_config, msg.data, msg.swap_source);
    }
}

void HostRuntime::on_set_param_message(const SetParamMessage& msg) const
{
    SegmentCommand command{
        .kind = SegmentCommand::Kind::SetParam, .node = msg.node_id, .param = msg.param
    };
    auto guard = m_segment_entry.lock();
    for (auto& [seg_id, entry] : *guard) {
        if (seg_id.chain == msg.chain_id && entry.segment->has_node(msg.node_id)) {
            entry.segment->post(atl::move(command));
            return;
        }
    }
    // The param can overtake the LOAD that creates its segment.
    for (const auto& [seg_id, def] : m_segment_definitions) {
        if (seg_id.chain != msg.chain_id) {
            continue;
        }
        for (const auto& node : def.nodes) {
            if (node.id != msg.node_id) {
                continue;
            }
            if (!stash_until_load(seg_id, atl::move(command))) {
                DXRT_LOG_WRN(
                    "[%s] SetParamMessage for node %u in unloaded chain %u",
                    m_host_name.c_str(),
                    msg.node_id,
                    msg.chain_id
                );
            }
            return;
        }
    }
    DXRT_LOG_WRN(
        "[%s] SetParamMessage for unknown node %u in chain %u",
        m_host_name.c_str(),
        msg.node_id,
        msg.chain_id
    );
}

void HostRuntime::flush_pending_node_info()
{
    for (const ChainId chain_id : m_local_chains) {
        const auto range = get_chain_state_range(chain_id);
        const bool all_idle = range.is_some() && range.get_unsafe().lowest == SegmentState::IDLE
            && range.get_unsafe().highest == SegmentState::IDLE;
        if (m_node_info_sent.contains(chain_id)) {
            if (!all_idle) {
                m_node_info_sent.erase(chain_id);
            }
            continue;
        }

        if (!all_idle) {
            continue;
        }

        auto all_nodes = [&] {
            atl::Vector<NodeInfo> result;
            auto guard = m_segment_entry.lock();
            for (auto& [seg_id, entry] : *guard) {
                if (entry.segment && entry.segment->chain_id() == chain_id) {
                    auto nodes = entry.segment->node_info();
                    for (auto& n : nodes) {
                        result.push_back(atl::move(n));
                    }
                }
            }
            return result;
        }();

        NodeInfoMessage response{
            .source_host = m_host_id, .chain_id = chain_id, .nodes = atl::move(all_nodes)
        };
        m_link->send(response);
        m_node_info_sent.insert(chain_id);
    }
}

atl::Option<HostRuntime::StateRange> HostRuntime::get_chain_state_range(
    atl::Option<ChainId> chain_id
) const
{
    auto guard = m_segment_entry.lock();
    atl::Option<StateRange> range = atl::None;

    for (const auto& [segment_id, entry] : *guard) {
        // Taps have no backing definition — exclude from convergence.
        if (m_segment_definitions.find(segment_id) == m_segment_definitions.end()) {
            continue;
        }
        if (chain_id.is_some() && segment_id.chain != chain_id.get_unsafe()) {
            continue;
        }
        const SegmentState state = entry.segment->state();
        if (range.is_none()) {
            range = atl::Some(StateRange{.lowest = state, .highest = state});
            continue;
        }
        auto& r = range.get_unsafe();
        r.lowest = atl::min(r.lowest, state);
        r.highest = atl::max(r.highest, state);
    }

    return range;
}

SegmentState HostRuntime::target_state_for(ControlCommand cmd)
{
    switch (cmd) {
        case ControlCommand::LOAD: return SegmentState::IDLE;
        case ControlCommand::UNLOAD: return SegmentState::LOADED;
        case ControlCommand::START: return SegmentState::PAUSED;
        case ControlCommand::STOP: return SegmentState::IDLE;
        case ControlCommand::PAUSE: return SegmentState::PAUSED;
        case ControlCommand::RESUME: return SegmentState::RUNNING;
    }
    return SegmentState::LOADED;
}

bool HostRuntime::steps_down(ControlCommand cmd)
{
    return cmd == ControlCommand::STOP || cmd == ControlCommand::PAUSE;
}

bool HostRuntime::create_tap_segment(NodeId tap_node_id, ParameterValues params)
{
    ChainSegmentId tap_seg_id = ChainSegmentId::make_tap(m_host_id);
    ChainSegmentDefinition def{
        .id = tap_seg_id,
        .nodes = {{.id = tap_node_id, .host = m_host_id, .parameters = atl::move(params)}},
        .upstream = atl::None,
        .downstream = atl::None
    };

    auto segment = ChainSegment::create(def, m_factory, m_host_name, m_link);
    if (!segment) {
        DXRT_LOG_ERR("[%s] Failed to create tap segment", m_host_name.c_str());
        return false;
    }

    // Not shared yet, so this thread owns it: run it before spawning its task.
    // It stays RUNNING; each set_tap() reconfigures it for the tapped output.
    segment->post({.kind = SegmentCommand::Kind::ConfigureAndIdle});
    segment->post({.kind = SegmentCommand::Kind::Start});
    segment->post({.kind = SegmentCommand::Kind::Resume});
    segment->poll();

    SegmentEntry entry(atl::move(segment));
    entry.task_id = spawn_poll_task(*entry.segment);
    m_segment_entry.lock()->emplace(tap_seg_id, atl::move(entry));

    DXRT_LOG_DBG("[%s] Tap segment created with node %u", m_host_name.c_str(), tap_node_id);
    return true;
}

void HostRuntime::on_tap_message(const TapMessage& msg) const
{
    SegmentCommand command{.kind = SegmentCommand::Kind::SetTap, .tap = msg.tap};
    auto guard = m_segment_entry.lock();
    auto iter = guard->find(msg.tapped_segment);
    if (iter == guard->end()) {
        // The tap can overtake the LOAD that creates its segment.
        if (m_segment_definitions.find(msg.tapped_segment) != m_segment_definitions.end()
            && stash_until_load(msg.tapped_segment, atl::move(command))) {
            return;
        }
        DXRT_LOG_WRN(
            "[%s] TapMessage for unloaded segment [C%u/H%u/S%u]",
            m_host_name.c_str(),
            msg.tapped_segment.chain,
            msg.tapped_segment.host,
            msg.tapped_segment.occurrence
        );
        return;
    }

    iter->second.segment->post(atl::move(command));
}

atl::Map<ChainSegmentId, ChainSegmentDefinition>
HostRuntime::build_segment_definitions(const Pipeline& pipeline, const HostId host_id)
{
    atl::Map<ChainSegmentId, ChainSegmentDefinition> result;

    for (const auto& chain : pipeline.chains) {
        auto segments = Pipeline::split_chain_into_segments(chain);

        for (auto& segment : segments) {
            if (segment.nodes.empty() || segment.nodes[0].host != host_id) {
                continue;
            }

            for (auto& node : segment.nodes) {
                auto parameters = chain.chain_parameters;
                parameters.append(node.parameters);
                node.parameters = atl::move(parameters);
            }

            result.insert(segment.id, atl::move(segment));
        }
    }

    return result;
}

void HostRuntime::validate_factory() const
{
    for (const auto& [seg_id, def] : m_segment_definitions) {
        for (const auto& node : def.nodes) {
            if (!m_factory.has(node.id)) {
                DXRT_LOG_ERR(
                    "[%s] Pipeline assigns NodeId %u to this host but no factory entry exists",
                    m_host_name.c_str(),
                    static_cast<unsigned>(node.id)
                );
            }
        }
    }
}

} // namespace ADI::dxrt
