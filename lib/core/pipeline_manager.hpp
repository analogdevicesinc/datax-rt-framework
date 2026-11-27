/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/atl.hpp"
#include "core/atomic.hpp"
#include "core/host_runtime.hpp"
#include "core/link_messages.hpp"
#include "core/message_link.hpp"
#include "core/mpsc_queue.hpp"
#include "core/mutex.hpp"
#include "core/pipeline.hpp"
#include "core/task_executor.hpp"

namespace ADI::dxrt {

/**
 * @brief Chain lifecycle state tracked by PipelineManager
 *
 * This is separate from SegmentState because PipelineManager
 * tracks the desired state across all hosts, while ChainSegment tracks
 * the actual state of a single segment.
 */
enum class ChainState : uint8_t
{
    UNLOADED = 0, // No segments created yet
    IDLE = 1, // Segments created & configured, ready to start
    PAUSED = 2, // After set_state(PAUSED)
    RUNNING = 3 // Actively polling
};

/// Lower-case name of @p state: "unloaded", "idle", "paused" or "running"
[[nodiscard]] const char* to_cstr(ChainState state);

/// Inverse of to_cstr(); atl::None for an unknown name
[[nodiscard]] atl::Option<ChainState> parse_chain_state(atl::StringView name);

/**
 * @brief Parent host pipeline coordinator
 *
 * Runs only on the parent host. Contains a HostRuntime for local segments
 * and coordinates chain lifecycle across all hosts via ControlMessages.
 *
 * Auto-progression: transitions step through intermediate states in both
 * directions (UNLOADED ↔ IDLE ↔ PAUSED ↔ RUNNING).
 *
 * One thread owns the manager: it constructs it, calls init_tap() during
 * setup, and then calls poll() and set_node_info_observer(). Any thread may
 * call the other methods, also from a node's poll() or an observer callback.
 * The mutators queue a request for the next poll(); the reads reflect accepted
 * requests at once, not what the hosts have reached. See
 * doc/explanation/threading.rst.
 */
class PipelineManager : public PipelineMessageHandler
{
public:
    /**
     * @brief Construct PipelineManager with Pipeline definition
     * @param pipeline Pipeline definition; only read during construction
     * @param factory Node factory for creating node instances
     * @param link Pointer to message link implementation
     * @param executor Executor for segment execution strategy
     */
    PipelineManager(
        const Pipeline& pipeline,
        NodeFactory factory,
        atl::RcPtr<MessageLink> link,
        atl::RcPtr<TaskExecutor> executor
    );

    PipelineManager(const PipelineManager&) = delete;
    PipelineManager(PipelineManager&&) = delete;
    PipelineManager& operator=(const PipelineManager&) = delete;
    PipelineManager& operator=(PipelineManager&&) = delete;

    /**
     * @brief Stops local segments, drops requests not yet applied, then sends
     * UNLOAD to every remote host
     */
    ~PipelineManager() override;

    /**
     * @brief Request a chain state, with auto-progression
     *
     * Both forward and backward transitions step through intermediate states:
     * UNLOADED ↔ IDLE ↔ PAUSED ↔ RUNNING
     *
     * The commands go out on the next poll(); reaching the state on every host
     * takes further polls, as config messages propagate through the chain.
     *
     * @param target Target ChainState
     * @param chain_id Optional chain to target. atl::None means all chains.
     * @return true if accepted, false if the chain is unknown
     */
    // NOLINTNEXTLINE(modernize-use-nodiscard): fire-and-forget callers are fine
    bool set_state(ChainState target, atl::Option<ChainId> chain_id = atl::None) const;

    /**
     * @brief Apply queued requests, pump the link and advance local segments
     *
     * Owning thread only.
     */
    void poll();

    /**
     * @brief Get cached node info for a chain
     * @param chain_id Chain to query
     * @return atl::Vector of NodeInfo from cache, empty if chain not ready or cache empty
     *
     * Node info is automatically sent when segments transition to IDLE state.
     */
    [[nodiscard]] atl::Vector<NodeInfo> get_node_info(ChainId chain_id) const;

    /**
     * @brief Set a parameter on a specific node (fire-and-forget)
     *
     * The node info cache is updated immediately; the node gets the value on
     * the next poll().
     *
     * @param chain_id Chain containing the target node
     * @param node_id Target node
     * @param param Parameter name, value, and optional channel
     * @return true if accepted, false if the node is not in the chain
     */
    // NOLINTNEXTLINE(modernize-use-nodiscard): fire-and-forget callers are fine
    bool set_param(ChainId chain_id, NodeId node_id, const ParameterValue& param) const;

    /**
     * @brief Initialize tap segment with a dedicated tap node
     *
     * Setup-time: call from the owning thread before poll() starts, and
     * before set_tap(). Later calls are ignored.
     * @param tap_node_id Node ID to use as the tap receiver
     * @param params Initial parameter values for the tap node
     */
    void init_tap(NodeId tap_node_id, ParameterValues params = {});

    /**
     * @brief Tap a node to observe its output, replacing any active tap
     * @param chain_id Chain containing the node to tap
     * @param node_id Node to tap
     * @return true if accepted, false if no tap node was initialized or the
     *         node is not in the chain
     */
    // NOLINTNEXTLINE(modernize-use-nodiscard): fire-and-forget callers are fine
    bool set_tap(ChainId chain_id, NodeId node_id) const;

    /**
     * @brief Clear current tap
     * @return true (also when no tap was active)
     */
    // NOLINTNEXTLINE(modernize-use-nodiscard): fire-and-forget callers are fine
    bool clear_tap() const;

    [[nodiscard]] atl::Option<ChainState> get_chain_state(ChainId chain_id) const;

    [[nodiscard]] atl::Option<NodeId> get_tap_node_id() const;

    /**
     * @brief Get the node currently being tapped
     * @return (chain, node) of the requested tap, atl::None if no tap is set
     */
    [[nodiscard]] atl::Option<atl::Pair<ChainId, NodeId>> get_active_tap() const;

    /**
     * @brief Set the callback run for every NodeInfoMessage received
     *
     * Owning thread only, at any time except from inside the observer itself: the
     * observer only runs within poll(). It runs without any manager lock held,
     * so it may call back into the manager.
     */
    void set_node_info_observer(atl::Function<void(const NodeInfoMessage&)> observer_function);

protected:
    struct TapState
    {
        ChainSegmentId segment;
        NodeId node_id;
    };

    atl::RcPtr<MessageLink> m_link;
    HostRuntime m_local_runtime;

    // Requested state per chain, as get_chain_state() reports it. Keys are
    // fixed at construction.
    Mutex<atl::Map<ChainId, ChainState>> m_requested_states;
    Mutex<atl::Map<ChainId, atl::Vector<NodeInfo>>> m_node_info_cache;
    // Requested tap, as get_active_tap() reports it.
    Mutex<atl::Option<TapState>> m_requested_tap;

    // Node-to-host lookup (built at construction from pipeline definition)
    atl::Map<atl::Pair<ChainId, NodeId>, HostId> m_node_to_host;

    atl::Option<NodeId> m_tap_node_id{};

    void on_node_info(const NodeInfoMessage& msg) const override;

    atl::Function<void(const NodeInfoMessage&)> m_node_info_observer;

private:
    // A queued mutation, carrying only where to go: poll() steps from what it
    // has applied so far.
    struct Request
    {
        enum class Kind : uint8_t
        {
            SetState,
            SetParam,
            SetTap,
        };

        Kind kind;
        ChainId chain{};
        ChainState state{};
        NodeId node{};
        HostId host{};
        ParameterValue param{};
        atl::Option<TapState> tap{};
    };

    // Backlog at which enqueue() warns, once per stall, that poll() isn't being called.
    static constexpr size_t BACKLOG_WARN = 64;

    void enqueue(Request&& request) const;
    // Caller holds m_requested_states; `requested` is the chain's entry in it.
    void request_state(ChainId chain_id, ChainState& requested, ChainState target) const;
    void apply(const Request& request);
    void apply_state(ChainId chain_id, ChainState target);
    void request_tap(const atl::Option<TapState>& tap) const;
    void apply_tap(const atl::Option<TapState>& tap);

    MpscQueue<Request> m_requests;
    AtomicFlag m_backlog_warned;

    // What poll() has sent so far; owning thread only.
    atl::Map<ChainId, ChainState> m_applied_states;
    atl::Option<TapState> m_applied_tap;
};

} // namespace ADI::dxrt
