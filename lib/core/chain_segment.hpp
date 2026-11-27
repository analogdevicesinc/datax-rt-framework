/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/atl.hpp"
#include "core/atomic.hpp"
#include "core/buffer.hpp"
#include "core/message_link.hpp"
#include "core/mpsc_queue.hpp"
#include "core/mutex.hpp"
#include "core/node.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline.hpp"
#include "core/segment_input.hpp"
#include "core/task_executor.hpp"

namespace ADI::dxrt {

/**
 * @brief A control request for one segment, applied by its owner on its next poll()
 */
struct SegmentCommand
{
    enum class Kind : uint8_t
    {
        ConfigureAndIdle, // head segment: configure nodes, LOADED -> IDLE
        Configure, // config-only DataMessage from upstream: reconfigure for `config`
        Start,
        Stop,
        Pause,
        Resume,
        SetParam,
        SetTap,
    };

    Kind kind;
    BufferConfig config{};
    NodeId node{};
    ParameterValue param{};
    atl::Option<TapConfig> tap{};
};

/**
 * @brief Contiguous chain segment running on a single host
 *
 * A ChainSegment represents a portion of a chain that executes on a single
 * host. ChainSegments are automatically created by HostRuntime from
 * ChainSegmentDefinitions. Never manually instantiated by the user.
 *
 * Only the thread running poll() touches the nodes; other threads use post()
 * and deliver(). poll() applies the posted commands, then takes the delivered
 * block, then runs the nodes.
 */
class ChainSegment
{
public:
    /**
     * @brief Factory method to create a fully-initialized ChainSegment
     *
     * Creates nodes from the definition and returns nullptr on failure.
     * If successful, the segment is in LOADED state with all nodes created.
     *
     * @param def ChainSegment definition containing node list and connection info
     * @param factory Node factory used to create node instances
     * @param host_name Display name for this host (used in log messages)
     * @param link Pointer to message link for remote communication
     * @return UniquePtr to ChainSegment on success, nullptr on failure
     */
    static atl::UniquePtr<ChainSegment> create(
        const ChainSegmentDefinition& def,
        const NodeFactory& factory,
        atl::String host_name,
        atl::RcPtr<MessageLink> link
    );

    ChainSegment(const ChainSegment&) = delete;
    ChainSegment(ChainSegment&&) = delete;
    ChainSegment& operator=(const ChainSegment&) = delete;
    ChainSegment& operator=(ChainSegment&&) = delete;
    ~ChainSegment() = default;

    [[nodiscard]] ChainId chain_id() const noexcept { return m_id.chain; }

    [[nodiscard]] SegmentState state() const { return m_state.load(); }

    [[nodiscard]] bool has_remote_input() const { return m_upstream.is_some(); }

    [[nodiscard]] bool has_node(NodeId node_id) const;

    /// Node info as of the segment's last entry into IDLE
    [[nodiscard]] atl::Vector<NodeInfo> node_info() const;

    void post(SegmentCommand command) const;

    /// See SegmentInput::deliver()
    void deliver(const BufferConfig& config, uint8_t* data, Buffer* swap_source = nullptr) const;

    void poll();

    /// Pause, then stop; no-op at IDLE or below (owner only)
    void step_down_to_idle();

    /// Notified on every post() and deliver(); set before the segment is shared
    void set_notifier(const TaskNotifier* notifier) { m_notifier = notifier; }

    /// Owner-only access to the first/last node
    [[nodiscard]] Node& entry_node() const
    {
        assert(!m_nodes.empty() && m_nodes[0] != nullptr);
        return *m_nodes[0];
    }

    [[nodiscard]] Node& exit_node() const
    {
        assert(!m_nodes.empty() && m_nodes[m_nodes.size() - 1] != nullptr);
        return *m_nodes[m_nodes.size() - 1];
    }

private:
    ChainSegment(
        const ChainSegmentDefinition& def,
        atl::String host_name,
        atl::RcPtr<MessageLink> link
    );

    void notify() const;
    void apply_commands();
    void apply(const SegmentCommand& command);
    void take_input();

    // Node-hook transitions; each is a no-op unless the segment is in its source state.
    void start();
    void stop();
    void pause();
    void resume();

    void configure_and_idle();
    void configure_internal();

    // Leaves the segment at IDLE; reconfigure_keeping_state() restores the state.
    void reconfigure(const BufferConfig& config);
    void reconfigure_keeping_state(const BufferConfig& config);

    // No-op if already at or above target.
    void drive_to(SegmentState target);

    void set_node_param(NodeId node_id, const ParameterValue& param);
    void set_tap(atl::Option<TapConfig> tap_config);
    void send_tap_config();

    // data == nullptr sends a config-only message.
    void send_data(
        ChainSegmentId endpoint,
        const BufferConfig& config,
        uint8_t* data,
        Buffer* swap_source = nullptr
    );

    // Entering IDLE refreshes the node info snapshot before publishing the state.
    void set_state_logged(SegmentState new_state);

    // Runner reads the snapshot once the chain is IDLE, so keep it current there.
    void refresh_node_info();
    [[nodiscard]] atl::Vector<NodeInfo> collect_node_info() const;

    atl::String m_host_name;
    ChainSegmentId m_id;
    Atomic<SegmentState> m_state{SegmentState::LOADED};

#ifdef DXRT_PROFILING_ENABLED
    char m_poll_trace_name[24];
#endif

    // Owner only
    // Asserted in create() that it hold at least one element and no null pointer
    atl::Vector<atl::UniquePtr<Node>> m_nodes;
    atl::Vector<ParameterValues> m_node_params; // Parameters for each node, passed to configure()
    atl::Option<TapConfig> m_tap{};
    bool m_params_warned{false};
    RcBuffer m_input_buffer; // Working input the entry node reads

    atl::Option<ChainSegmentId> m_upstream;
    atl::Option<ChainSegmentId> m_downstream;

    // Cross-thread entry points
    MpscQueue<SegmentCommand> m_inbox;
    SegmentInput m_input;
    Mutex<atl::Vector<NodeInfo>> m_node_info;
    const TaskNotifier* m_notifier = nullptr;

    atl::RcPtr<MessageLink> m_link;
};

} // namespace ADI::dxrt
