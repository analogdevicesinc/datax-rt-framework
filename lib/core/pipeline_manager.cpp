/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/pipeline_manager.hpp"

#include "atl/set.hpp"
#include "core/link_messages.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(pipeline_manager, DXRT_LOG_LEVEL);
#include "modules/profiling/profiling.hpp"

namespace ADI::dxrt {

namespace {
    constexpr ChainState ALL_CHAIN_STATES[] =
        {ChainState::UNLOADED, ChainState::IDLE, ChainState::PAUSED, ChainState::RUNNING};
} // namespace

const char* to_cstr(ChainState state)
{
    switch (state) {
        case ChainState::UNLOADED: return "unloaded";
        case ChainState::IDLE: return "idle";
        case ChainState::PAUSED: return "paused";
        case ChainState::RUNNING: return "running";
    }
    return "unknown";
}

atl::Option<ChainState> parse_chain_state(atl::StringView name)
{
    for (const ChainState state : ALL_CHAIN_STATES) {
        if (name == to_cstr(state)) {
            return atl::Some(state);
        }
    }
    return atl::None;
}

static ChainState next_state(ChainState s)
{
    switch (s) {
        case ChainState::UNLOADED: return ChainState::IDLE;
        case ChainState::IDLE: return ChainState::PAUSED;
        case ChainState::PAUSED:
        case ChainState::RUNNING: return ChainState::RUNNING;
    }
    return s;
}

static ChainState prev_state(ChainState s)
{
    switch (s) {
        case ChainState::RUNNING: return ChainState::PAUSED;
        case ChainState::PAUSED: return ChainState::IDLE;
        case ChainState::IDLE:
        case ChainState::UNLOADED: return ChainState::UNLOADED;
    }
    return s;
}

static ControlCommand command_for_transition(ChainState from, ChainState to)
{
    if (from < to) {
        switch (from) {
            case ChainState::UNLOADED: return ControlCommand::LOAD;
            case ChainState::IDLE: return ControlCommand::START;
            case ChainState::PAUSED: return ControlCommand::RESUME;
            default: break;
        }
    } else {
        switch (from) {
            case ChainState::RUNNING: return ControlCommand::PAUSE;
            case ChainState::PAUSED: return ControlCommand::STOP;
            case ChainState::IDLE: return ControlCommand::UNLOAD;
            default: break;
        }
    }
    return ControlCommand::LOAD;
}

PipelineManager::PipelineManager(
    const Pipeline& pipeline,
    NodeFactory factory,
    atl::RcPtr<MessageLink> link,
    atl::RcPtr<TaskExecutor> executor
) :
    m_link(link),
    m_local_runtime(pipeline, atl::move(factory), atl::move(link), atl::move(executor))
{
    m_link->set_listener(&m_local_runtime, this);

    DXRT_PROFILING_INIT(m_link->get_host_id());
    DXRT_STACK_MARK();

    auto states = m_requested_states.lock();
    for (const auto& chain : pipeline.chains) {
        states->insert(chain.id, ChainState::UNLOADED);
        m_applied_states.insert(chain.id, ChainState::UNLOADED);
        for (const auto& node : chain.nodes) {
            m_node_to_host.insert(atl::Pair<ChainId, NodeId>{chain.id, node.id}, node.host);
        }
    }
}

void PipelineManager::init_tap(NodeId tap_node_id, ParameterValues params)
{
    if (m_tap_node_id.is_some()) {
        DXRT_LOG_WRN("init_tap: tap node %u already initialized", m_tap_node_id.get_unsafe());
        return;
    }
    if (m_local_runtime.create_tap_segment(tap_node_id, atl::move(params))) {
        m_tap_node_id = atl::Some(tap_node_id);
    }
}

PipelineManager::~PipelineManager()
{
    // Join local segment tasks first: their nodes may call back into this
    // manager, whose members are destroyed before m_local_runtime.
    m_local_runtime.unload_segments(atl::None);

    // Requests still queued are dropped with m_requests; only UNLOAD goes out.
    HostId local_host = m_link->get_host_id();
    atl::Set<HostId> visited;
    for (const auto& [key, host] : m_node_to_host) {
        if (host != local_host && !visited.contains(host)) {
            visited.insert(host);
            m_link->send(
                {.command = ControlCommand::UNLOAD,
                 .dest_host = atl::Some(host),
                 .chain_id = atl::None}
            );
        }
    }
}

void PipelineManager::enqueue(Request&& request) const
{
    const size_t backlog = m_requests.push(atl::move(request));
    if (backlog > BACKLOG_WARN && !m_backlog_warned.test_and_set()) {
        DXRT_LOG_WRN("%zu requests queued: is poll() being called?", backlog);
    }
}

bool PipelineManager::set_state(ChainState target, atl::Option<ChainId> chain_id) const
{
    auto states = m_requested_states.lock();
    if (chain_id.is_some()) {
        auto iter = states->find(chain_id.get_unsafe());
        if (iter == states->end()) {
            return false;
        }
        request_state(iter->first, iter->second, target);
        return true;
    }
    for (auto& [id, state] : *states) {
        request_state(id, state, target);
    }
    return true;
}

void PipelineManager::request_state(
    ChainId chain_id,
    ChainState& requested,
    ChainState target
) const
{
    // Queued even if already requested: poll() steps from what it has sent, so
    // repeating a request retries one whose send failed.
    requested = target;
    enqueue({.kind = Request::Kind::SetState, .chain = chain_id, .state = target});
}

void PipelineManager::poll()
{
    // Apply first, so a request made before this poll() takes effect within it.
    m_requests.drain([this](Request&& request) { apply(request); });
    // Re-arm the backlog warning, so a later stall warns again.
    m_backlog_warned.clear();
    m_link->poll();
    m_local_runtime.try_advance();
}

void PipelineManager::apply(const Request& request)
{
    switch (request.kind) {
        case Request::Kind::SetState: apply_state(request.chain, request.state); break;
        case Request::Kind::SetParam:
            m_link->send(
                SetParamMessage{
                    .dest_host = request.host,
                    .chain_id = request.chain,
                    .node_id = request.node,
                    .param = request.param
                }
            );
            break;
        case Request::Kind::SetTap: apply_tap(request.tap); break;
    }
}

void PipelineManager::apply_state(ChainId chain_id, ChainState target)
{
    static_assert(ChainState::UNLOADED < ChainState::IDLE);
    static_assert(ChainState::IDLE < ChainState::PAUSED);
    static_assert(ChainState::PAUSED < ChainState::RUNNING);

    ChainState& current = m_applied_states[chain_id];
    while (current != target) {
        const ChainState next = (current < target) ? next_state(current) : prev_state(current);
        const ControlCommand cmd = command_for_transition(current, next);

        if (!m_link->send(
                {.command = cmd, .dest_host = atl::None, .chain_id = atl::Some(chain_id)}
            )) {
            // Stay at the last step the hosts got; a later request steps on from there.
            DXRT_LOG_ERR(
                "chain %u: failed to send control command %u", chain_id, static_cast<unsigned>(cmd)
            );
            return;
        }
        current = next;
        if (current == ChainState::UNLOADED) {
            m_node_info_cache.lock()->erase(chain_id);
        }
    }
}

atl::Vector<NodeInfo> PipelineManager::get_node_info(ChainId chain_id) const
{
    const auto state = get_chain_state(chain_id);
    if (state.is_none() || state.get_unsafe() < ChainState::IDLE) {
        return {};
    }

    auto guard = m_node_info_cache.lock();
    auto it = guard->find(chain_id);
    if (it != guard->end()) {
        return it->second;
    }
    return {};
}

bool PipelineManager::set_param(ChainId chain_id, NodeId node_id, const ParameterValue& param) const
{
    atl::Pair<ChainId, NodeId> node_key{chain_id, node_id};
    auto host_it = m_node_to_host.find(node_key);
    if (host_it == m_node_to_host.end()) {
        return false;
    }

    // Update the cache now, so a read right after this call sees the value.
    // Queue under the same lock, so the node gets values in cache order.
    auto guard = m_node_info_cache.lock();
    auto chain_it = guard->find(chain_id);
    if (chain_it != guard->end()) {
        for (auto& node_info : chain_it->second) {
            if (node_info.node_id != node_id) {
                continue;
            }
            for (auto& pi : node_info.params) {
                if (pi.name != param.name) {
                    continue;
                }
                if (param.channel.is_some()) {
                    size_t ch = param.channel.get_unsafe();
                    if (ch < pi.values.size()) {
                        pi.values[ch] = param.value;
                    }
                } else {
                    // No channel: the node applies the value to every channel
                    for (auto& value : pi.values) {
                        value = param.value;
                    }
                }
                break;
            }
            break;
        }
    }

    enqueue(
        {.kind = Request::Kind::SetParam,
         .chain = chain_id,
         .node = node_id,
         .host = host_it->second,
         .param = param}
    );
    return true;
}

void PipelineManager::on_node_info(const NodeInfoMessage& msg) const
{
    {
        auto guard = m_node_info_cache.lock();
        auto& vec = (*guard)[msg.chain_id];

        for (const auto& new_node : msg.nodes) {
            bool found = false;
            for (auto& existing : vec) {
                if (existing.node_id == new_node.node_id) {
                    existing = new_node;
                    found = true;
                    break;
                }
            }
            if (!found) {
                vec.push_back(new_node);
            }
        }
    }
    // Outside the lock: the observer may call back into get_node_info().
    if (m_node_info_observer) {
        m_node_info_observer(msg);
    }
}

bool PipelineManager::set_tap(ChainId chain_id, NodeId node_id) const
{
    // Without a tap node the tapped data would have no receiver
    if (m_tap_node_id.is_none()) {
        return false;
    }
    auto host_it = m_node_to_host.find(atl::Pair<ChainId, NodeId>{chain_id, node_id});
    if (host_it == m_node_to_host.end()) {
        return false;
    }
    const TapState tap{
        .segment = ChainSegmentId{.host = host_it->second, .chain = chain_id, .occurrence = 0},
        .node_id = node_id
    };

    request_tap(atl::Some(tap));
    return true;
}

bool PipelineManager::clear_tap() const
{
    request_tap(atl::None);
    return true;
}

void PipelineManager::request_tap(const atl::Option<TapState>& tap) const
{
    // Queue under the lock, so the last request queued is the one reported.
    auto requested = m_requested_tap.lock();
    *requested = tap;
    enqueue({.kind = Request::Kind::SetTap, .tap = tap});
}

void PipelineManager::apply_tap(const atl::Option<TapState>& tap)
{
    if (m_applied_tap.is_some()) {
        const auto& old_tap = m_applied_tap.get_unsafe();
        m_link->send(
            TapMessage{
                .dest_host = old_tap.segment.host,
                .tapped_segment = old_tap.segment,
                .tap = atl::None
            }
        );
    }
    m_applied_tap = tap;
    if (tap.is_some()) {
        const auto& new_tap = tap.get_unsafe();
        m_link->send(
            TapMessage{
                .dest_host = new_tap.segment.host,
                .tapped_segment = new_tap.segment,
                .tap = atl::Some(
                    TapConfig{
                        .node_id = new_tap.node_id,
                        .segment = ChainSegmentId::make_tap(m_link->get_host_id())
                    }
                )
            }
        );
    }
}

atl::Option<ChainState> PipelineManager::get_chain_state(ChainId chain_id) const
{
    return m_requested_states.lock()->at(chain_id).map([](const ChainState& state) {
        return state;
    });
}

atl::Option<NodeId> PipelineManager::get_tap_node_id() const
{
    return m_tap_node_id;
}

atl::Option<atl::Pair<ChainId, NodeId>> PipelineManager::get_active_tap() const
{
    return m_requested_tap.lock()->map([](const TapState& tap) {
        return atl::Pair<ChainId, NodeId>{tap.segment.chain, tap.node_id};
    });
}

void PipelineManager::set_node_info_observer(
    atl::Function<void(const NodeInfoMessage&)> observer_function
)
{
    m_node_info_observer = atl::move(observer_function);
}

} // namespace ADI::dxrt
