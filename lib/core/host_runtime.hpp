/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/atl.hpp"
#include "atl/map.hpp"
#include "atl/set.hpp"
#include "core/atomic.hpp"
#include "core/chain_segment.hpp"
#include "core/message_link.hpp"
#include "core/mpsc_queue.hpp"
#include "core/mutex.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline.hpp"
#include "core/task_executor.hpp"

namespace ADI::dxrt {

/**
 * @brief Per-host runtime
 *
 * Runs in every host. Implements HostMessageHandler to receive messages, and
 * creates this host's segments of a chain on LOAD, each polled by its own
 * executor task. The runner (the thread calling try_advance()) owns the
 * command machine; see doc/explanation/threading.rst.
 */
class HostRuntime final : public HostMessageHandler
{
    friend class PipelineManager;

    struct SegmentEntry
    {
        atl::UniquePtr<ChainSegment> segment;
        TaskExecutor::TaskId task_id = TaskExecutor::INVALID_TASK;

        SegmentEntry() = default;

        explicit SegmentEntry(atl::UniquePtr<ChainSegment>&& chain_segment) :
            segment(atl::move(chain_segment))
        {
        }
    };

public:
    HostRuntime(
        const Pipeline& pipeline,
        NodeFactory factory,
        atl::RcPtr<MessageLink> link,
        atl::RcPtr<TaskExecutor> executor
    );

    HostRuntime(const HostRuntime&) = delete;
    HostRuntime(HostRuntime&&) = delete;
    HostRuntime& operator=(const HostRuntime&) = delete;
    HostRuntime& operator=(HostRuntime&&) = delete;

    ~HostRuntime() override;

    [[nodiscard]] bool should_shutdown() const { return m_shutdown_requested.test(); }

    /**
     * @brief Run one round: progress commands, poll segments, progress again
     *
     * Runner thread only. Completes the active command once every segment has
     * reached its target, then dispatches the next, so each state step takes
     * one call under CooperativeExecutor.
     */
    void try_advance();

private:
    void on_control_message(const ControlMessage& msg) const override;
    void on_data_message(const DataMessage& msg) const override;
    void on_set_param_message(const SetParamMessage& msg) const override;
    void on_tap_message(const TapMessage& msg) const override;

    struct StateRange
    {
        SegmentState lowest;
        SegmentState highest;
    };

    bool create_tap_segment(NodeId tap_node_id, ParameterValues params);
    [[nodiscard]] atl::Option<StateRange> get_chain_state_range(
        atl::Option<ChainId> chain_id
    ) const;
    void flush_pending_node_info();
    void execute_command(const ControlMessage& msg);
    void materialize_segments(atl::Option<ChainId> chain_id);
    void drive_head_segments_to_idle(atl::Option<ChainId> chain_id);
    template<typename F>
    void for_each_segment(atl::Option<ChainId> chain_id, F&& action) const;
    void unload_segments(atl::Option<ChainId> chain_id);
    [[nodiscard]] TaskExecutor::TaskId spawn_poll_task(ChainSegment& segment) const;
    void stash_config(const ChainSegmentId& segment_id, const BufferConfig& config) const;
    [[nodiscard]] bool
    stash_until_load(const ChainSegmentId& segment_id, SegmentCommand&& command) const;
    void count_queued_loads(atl::Option<ChainId> chain_id, bool queued) const;
    [[nodiscard]] bool advance_active_command();
    void advance_commands();
    [[nodiscard]] bool dispatch_next_command();

    static bool chain_matches(atl::Option<ChainId> filter, const ChainSegment& seg);
    static SegmentState target_state_for(ControlCommand cmd);
    static bool steps_down(ControlCommand cmd);
    void validate_factory() const;
    static atl::Map<ChainSegmentId, ChainSegmentDefinition>
    build_segment_definitions(const Pipeline& pipeline, HostId host_id);

    HostId m_host_id;
    atl::String m_host_name;
    NodeFactory m_factory;
    atl::RcPtr<MessageLink> m_link;
    atl::RcPtr<TaskExecutor> m_executor;

    atl::Map<ChainSegmentId, ChainSegmentDefinition> m_segment_definitions;
    atl::Set<ChainId> m_local_chains;

    // Never held across m_link->send(): collect under the lock, then send.
    Mutex<atl::Map<ChainSegmentId, SegmentEntry>> m_segment_entry;

    // Commands for segments not created yet, posted in order when LOAD creates
    // them. An upstream config can beat this host's LOAD, so the latest is always
    // kept; params and taps follow their LOAD, so only while one is queued.
    struct Stash
    {
        atl::Map<ChainId, uint32_t> queued_loads;
        atl::Map<ChainSegmentId, atl::Vector<SegmentCommand>> commands;
    };

    Mutex<Stash> m_stash;

    AtomicFlag m_shutdown_requested;

    // push() from any thread: a link may deliver control messages from a
    // segment thread (StreamLink pumps RX while send() waits for credits).
    // Everything else on the runner only.
    struct CommandMachine
    {
        void push(const ControlMessage& msg) const { queue.push(msg); }

        [[nodiscard]] atl::Option<ControlMessage> active() const { return active_command; }

        void complete_active() { active_command = atl::None; }

        atl::Option<ControlMessage> dispatch_next()
        {
            auto front = queue.try_pop();
            if (front.is_none()) {
                return atl::None;
            }
            const ControlMessage msg = front.get_unsafe();
            if (msg.command != ControlCommand::UNLOAD) { // UNLOAD is synchronous
                active_command = atl::Some(msg);
            }
            return atl::Some(msg);
        }

        MpscQueue<ControlMessage> queue;
        atl::Option<ControlMessage> active_command;
    };

    CommandMachine m_commands;

    atl::Set<ChainId> m_node_info_sent;
};

} // namespace ADI::dxrt
