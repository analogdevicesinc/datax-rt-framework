/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "core/chain_segment.hpp"
#include "core/cooperative_executor.hpp"
#include "core/host_runtime.hpp"
#include "core/local_link.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_manager.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"
#include "mock_message_link.hpp"
#include "mock_node.hpp"
#include "modules/thread_per_task_executor.hpp"
#include "test_helpers.hpp"

using namespace ADI::dxrt;
using namespace ADI::dxrt::testing;

// =============================================================================
// HostRuntime Tests
// =============================================================================

TEST_CASE(host_runtime_load_sends_config_downstream_for_multi_host)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_two_host_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    ASSERT_TRUE(was_config_sent_to_host(*link, 1));
}

// Regression: mirrors the UART/TCP drain order where poll() coalesces a LOAD
// control message and the config-only DataMessage for a remote-input segment
// into a single receive burst. The config must not be dropped — the segment is
// materialized eagerly at LOAD receive time, so the config finds its target and
// the segment reaches IDLE.
//
// The child host (host 1) owns only the remote-input segment, so the chain
// aggregate reaches IDLE only once that segment is configured. Reaching IDLE
// flushes a NodeInfoMessage — its presence proves the config was delivered
// rather than dropped.
TEST_CASE(host_runtime_load_then_coalesced_config_reaches_idle)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1); // child = host 1
    link->set_deliver_broadcasts_to_listener(false);
    Pipeline pipeline = create_two_host_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    // Host 1's segment has remote input (upstream on host 0).
    ChainSegmentId remote_seg{.host = 1, .chain = 1, .occurrence = 0};

    // Single coalesced burst: LOAD control message, then the config-only data
    // message for the remote-input segment — all before try_advance().
    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});

    BufferConfig cfg{
        .elements_per_channel = 16, .element_size = sizeof(uint32_t), .channels_count = 1
    };
    DataMessage config_msg{};
    config_msg.source_host = 0;
    config_msg.dest_host = 1;
    config_msg.dest_segment = remote_seg;
    config_msg.buffer_config = cfg;
    config_msg.data = nullptr; // config-only

    send_to(runtime, config_msg);

    runtime.try_advance();

    // Chain reached IDLE (segment configured, not dropped) → NodeInfo flushed.
    ASSERT_FALSE(link->get_sent_node_info_messages().empty());
}

TEST_CASE(host_runtime_full_lifecycle)
{
    auto link = atl::make_rc<LocalLink>();
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::START, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::RESUME, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::PAUSE, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::RESUME, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::STOP, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::UNLOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
}

TEST_CASE(host_runtime_shutdown_after_unload_all)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    ASSERT_FALSE(runtime.should_shutdown());

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::None});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::UNLOAD, .chain_id = atl::None});
    runtime.try_advance();

    ASSERT_TRUE(runtime.should_shutdown());
}

// Smoke test: delivering data to an unknown segment must not crash.
TEST_CASE(host_runtime_data_for_unknown_segment)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    DataMessage msg{};
    msg.dest_segment = ChainSegmentId{.host = 99, .chain = 99, .occurrence = 99};
    msg.data = nullptr;

    send_to(runtime, msg);
    ASSERT_FALSE(runtime.should_shutdown());
}

TEST_CASE(host_runtime_three_host_middle_host)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    Pipeline pipeline = create_three_host_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    // Middle host has remote input — it created the segment (LOADED) but won't
    // configure until upstream sends config. Deliver config from host 0.
    ChainSegmentId mid_seg{.host = 1, .chain = 1, .occurrence = 0};
    BufferConfig cfg{
        .elements_per_channel = 16, .element_size = sizeof(uint32_t), .channels_count = 1
    };
    DataMessage config_msg{};
    config_msg.source_host = 0;
    config_msg.dest_host = 1;
    config_msg.dest_segment = mid_seg;
    config_msg.buffer_config = cfg;
    config_msg.data = nullptr;
    send_to(runtime, config_msg);
    runtime.try_advance(); // the segment applies the config on its next poll

    // Middle host should now have propagated config downstream to host 2
    ASSERT_TRUE(was_config_sent_to_host(*link, 2));
}

TEST_CASE(host_runtime_foreign_chain_command_does_not_wedge_queue)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1); // head-only host
    link->set_deliver_broadcasts_to_listener(false);

    Pipeline pipeline{};
    pipeline.name = "TwoChainCrossHost";

    ChainDefinition chain1{};
    chain1.id = 1;
    chain1.name = "HostZeroOnly";
    chain1.nodes.push_back(make_node(10, 0));

    ChainDefinition chain2{};
    chain2.id = 2;
    chain2.name = "HostOneToHostZero";
    chain2.nodes.push_back(make_node(20, 1)); // head on host 1
    chain2.nodes.push_back(make_node(30, 0)); // tail on host 0

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    // Manager broadcasts LOAD(chain 1) first (host 1 owns nothing in it), then
    // LOAD(chain 2) (host 1 owns its head).
    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{2})});
    runtime.try_advance();

    // Chain 2's head must have reached IDLE and pushed its config to host 0.
    ASSERT_TRUE(was_config_sent_to_host(*link, 0));
}

// =============================================================================
// PipelineManager Test Fixture
// =============================================================================

struct PipelineManagerFixture
{
    atl::RcPtr<mocks::MockMessageLink> link;
    Pipeline pipeline;
    PipelineManager pm;

    explicit PipelineManagerFixture(Pipeline p = create_simple_pipeline()) :
        link(atl::make_rc<mocks::MockMessageLink>(0)),
        pipeline(atl::move(p)),
        pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>())
    {
        link->set_deliver_broadcasts_to_listener(true);
        link->clear_recorded_messages();
    }
};

// =============================================================================
// PipelineManager Tests
// =============================================================================

TEST_CASE(pipeline_manager_sets_link_listener)
{
    PipelineManagerFixture fixture;
    ASSERT_NOT_NULL(fixture.link->get_host_listener());
    ASSERT_NOT_NULL(fixture.link->get_pipeline_listener());
}

// =============================================================================
// set_state() Forward Auto-Progression Tests
// =============================================================================

TEST_CASE(set_state_from_unloaded_to_running_sends_load_start_resume_in_order)
{
    PipelineManagerFixture fixture;
    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 3U);
    ASSERT_EQ(msgs[0].command, ControlCommand::LOAD);
    ASSERT_EQ(msgs[1].command, ControlCommand::START);
    ASSERT_EQ(msgs[2].command, ControlCommand::RESUME);
}

TEST_CASE(set_state_from_unloaded_to_paused_sends_load_start)
{
    PipelineManagerFixture fixture;
    ASSERT_TRUE(fixture.pm.set_state(ChainState::PAUSED, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 2U);
    ASSERT_EQ(msgs[0].command, ControlCommand::LOAD);
    ASSERT_EQ(msgs[1].command, ControlCommand::START);
}

TEST_CASE(set_state_from_unloaded_to_idle_sends_only_load)
{
    PipelineManagerFixture fixture;
    ASSERT_TRUE(fixture.pm.set_state(ChainState::IDLE, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::LOAD);
}

TEST_CASE(set_state_from_idle_to_running_sends_start_resume)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::IDLE, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 2U);
    ASSERT_EQ(msgs[0].command, ControlCommand::START);
    ASSERT_EQ(msgs[1].command, ControlCommand::RESUME);
}

TEST_CASE(set_state_from_paused_to_running_sends_only_resume)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::PAUSED, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::RESUME);
}

// =============================================================================
// set_state() Backward Auto-Progression Tests
// =============================================================================

TEST_CASE(set_state_from_running_to_paused_sends_only_pause)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::PAUSED, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::PAUSE);
}

TEST_CASE(set_state_from_running_to_idle_sends_pause_stop_in_order)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::IDLE, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 2U);
    ASSERT_EQ(msgs[0].command, ControlCommand::PAUSE);
    ASSERT_EQ(msgs[1].command, ControlCommand::STOP);
}

TEST_CASE(set_state_from_running_to_unloaded_sends_pause_stop_unload_in_order)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::UNLOADED, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 3U);
    ASSERT_EQ(msgs[0].command, ControlCommand::PAUSE);
    ASSERT_EQ(msgs[1].command, ControlCommand::STOP);
    ASSERT_EQ(msgs[2].command, ControlCommand::UNLOAD);
}

TEST_CASE(set_state_from_paused_to_idle_sends_only_stop)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::PAUSED, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::IDLE, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::STOP);
}

TEST_CASE(set_state_from_paused_to_unloaded_sends_stop_unload_in_order)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::PAUSED, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::UNLOADED, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 2U);
    ASSERT_EQ(msgs[0].command, ControlCommand::STOP);
    ASSERT_EQ(msgs[1].command, ControlCommand::UNLOAD);
}

TEST_CASE(set_state_from_idle_to_unloaded_sends_only_unload)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::IDLE, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::UNLOADED, atl::Some(ChainId{1})));
    fixture.pm.poll();

    const auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::UNLOAD);
}

// =============================================================================
// set_state() Edge Cases
// =============================================================================

TEST_CASE(set_state_same_state_is_noop)
{
    PipelineManagerFixture fixture;
    fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    fixture.pm.poll();
    fixture.link->clear_recorded_messages();

    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    ASSERT_EQ(fixture.link->broadcast_count(), 0U);
}

// A failed send stops the stepping; repeating the request retries from the
// last command the hosts got.
TEST_CASE(set_state_stops_at_failed_send)
{
    PipelineManagerFixture fixture;
    fixture.link->set_control_send_result(false);
    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    auto msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 1U);
    ASSERT_EQ(msgs[0].command, ControlCommand::LOAD);

    fixture.link->set_control_send_result(true);
    fixture.link->clear_recorded_messages();
    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    fixture.pm.poll();

    msgs = fixture.link->get_sent_control_messages();
    ASSERT_EQ(msgs.size(), 3U);
    ASSERT_EQ(msgs[0].command, ControlCommand::LOAD);
    ASSERT_EQ(msgs[1].command, ControlCommand::START);
    ASSERT_EQ(msgs[2].command, ControlCommand::RESUME);
}

TEST_CASE(set_state_unknown_chain_returns_false)
{
    PipelineManagerFixture fixture;
    ASSERT_FALSE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{99})));
    fixture.pm.poll();
}

TEST_CASE(set_state_all_chains_broadcasts_to_all)
{
    PipelineManagerFixture fixture(create_two_chain_pipeline());

    ASSERT_TRUE(fixture.pm.set_state(ChainState::IDLE, atl::None));
    fixture.pm.poll();

    ASSERT_TRUE(fixture.link->was_command_broadcast(ControlCommand::LOAD, 1));
    ASSERT_TRUE(fixture.link->was_command_broadcast(ControlCommand::LOAD, 2));
}

TEST_CASE(pipeline_manager_destructor_sends_unload_to_remote)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    Pipeline pipeline = create_three_host_pipeline();

    {
        PipelineManager pm(
            pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>()
        );
        link->clear_recorded_messages();
        // Destructor should send UNLOAD to remote hosts
    }

    ASSERT_TRUE(link->was_command_broadcast(ControlCommand::UNLOAD));
}

// =============================================================================
// HostRuntime Auto Param Send Tests
// =============================================================================

namespace {

// Values of node_id's "gain" in the first NodeInfo sent for it
atl::Option<atl::Vector<atl::String>> sent_gain(const mocks::MockMessageLink& link, NodeId node_id)
{
    for (const auto& msg : link.get_sent_node_info_messages()) {
        for (const auto& node : msg.nodes) {
            for (const auto& param : node.params) {
                if (node.node_id == node_id && param.name == "gain") {
                    return atl::Some(param.values);
                }
            }
        }
    }
    return atl::None;
}

} // namespace

TEST_CASE(host_runtime_auto_sends_node_info_on_load)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(
        runtime,
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{1})}
    );
    runtime.try_advance();

    const auto sent_msgs = link->get_sent_node_info_messages();
    ASSERT_FALSE(sent_msgs.empty());
    ASSERT_EQ(sent_msgs[0].source_host, 0U);
    ASSERT_EQ(sent_msgs[0].chain_id, 1U);
}

TEST_CASE(host_runtime_auto_send_includes_node_params)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_params_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(
        runtime,
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{1})}
    );
    runtime.try_advance();

    const auto gain = sent_gain(*link, 10);
    ASSERT_TRUE(gain.is_some());
    ASSERT_EQ(gain.get_unsafe().size(), 1U);
}

// =============================================================================
// HostRuntime SET_PARAM Tests
// =============================================================================

TEST_CASE(host_runtime_set_param_reaches_node)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    pm.set_state(ChainState::IDLE, atl::Some(ChainId{1}));
    pm.poll();

    ParameterValue param{};
    param.name = "gain";
    param.value = "5.0";
    param.channel = atl::None;

    ASSERT_TRUE(pm.set_param(1, 10, param));
}

// The PM sends LOAD and a SetParam in one poll; the host creates the segment
// only when it runs the LOAD, so the param must wait for it.
TEST_CASE(host_runtime_set_param_before_load_runs_reaches_node)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_params_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(
        runtime,
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{1})}
    );
    send_to(
        runtime,
        SetParamMessage{
            .dest_host = 0, .chain_id = 1, .node_id = 10, .param = {.name = "gain", .value = "5.0"}
        }
    );
    runtime.try_advance();

    const auto gain = sent_gain(*link, 10);
    ASSERT_TRUE(gain.is_some());
    ASSERT_TRUE(gain.get_unsafe()[0] == "5.0");
}

// Without a LOAD queued, a param for a chain that isn't loaded is dropped,
// not replayed at the next LOAD.
TEST_CASE(host_runtime_set_param_for_unloaded_chain_is_dropped)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_params_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(
        runtime,
        SetParamMessage{
            .dest_host = 0, .chain_id = 1, .node_id = 10, .param = {.name = "gain", .value = "5.0"}
        }
    );
    send_to(
        runtime,
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{1})}
    );
    runtime.try_advance();

    const auto gain = sent_gain(*link, 10);
    ASSERT_TRUE(gain.is_some());
    ASSERT_TRUE(gain.get_unsafe()[0] == "default");
}

// Smoke test: set_param for an unknown node must not crash (logs a warning).
TEST_CASE(host_runtime_set_param_unknown_node_logs_warning)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    HostRuntime runtime(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    send_to(
        runtime,
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{1})}
    );
    runtime.try_advance();

    SetParamMessage msg{};
    msg.dest_host = 0;
    msg.chain_id = 1;
    msg.node_id = 9999;
    msg.param.name = "gain";
    msg.param.value = "5.0";

    send_to(runtime, msg);
    ASSERT_FALSE(runtime.should_shutdown());
}

// =============================================================================
// PipelineManager get_node_info Tests
// =============================================================================

TEST_CASE(pipeline_manager_get_node_info_returns_empty_for_unloaded_chain)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    auto nodes = pm.get_node_info(1);
    ASSERT_TRUE(nodes.empty());
}

TEST_CASE(pipeline_manager_get_node_info_collects_responses)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    pm.poll();

    auto nodes = pm.get_node_info(1);
    ASSERT_FALSE(nodes.empty());
}

TEST_CASE(set_state_unloaded_clears_node_info_cache)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());
    pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1}));
    pm.poll();
    ASSERT_FALSE(pm.get_node_info(1).empty());

    pm.set_state(ChainState::UNLOADED, atl::Some(ChainId{1}));
    pm.poll();
    ASSERT_TRUE(pm.get_node_info(1).empty());
}

// =============================================================================
// PipelineManager set_param Tests
// =============================================================================

TEST_CASE(pipeline_manager_set_param_sends_message)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    ParameterValue param{};
    param.name = "gain";
    param.value = "2.5";
    param.channel = atl::None;

    ASSERT_TRUE(pm.set_param(1, 10, param));
    pm.poll();

    const auto sent = link->get_sent_set_param_messages();
    ASSERT_EQ(sent.size(), 1U);
    ASSERT_EQ(sent[0].chain_id, 1U);
    ASSERT_EQ(sent[0].node_id, 10U);
    ASSERT_EQ(sent[0].dest_host, 0U);
    ASSERT_TRUE(sent[0].param.name == "gain");
}

TEST_CASE(pipeline_manager_set_param_with_channel)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_test_factory(), link, atl::make_rc<CooperativeExecutor>());

    ParameterValue param{};
    param.name = "offset";
    param.value = "100";
    param.channel = atl::Some(ChannelIndex{2});

    ASSERT_TRUE(pm.set_param(1, 20, param));
    pm.poll();

    const auto sent = link->get_sent_set_param_messages();
    ASSERT_EQ(sent.size(), 1U);
    ASSERT_TRUE(sent[0].param.channel.is_some());
    ASSERT_EQ(sent[0].param.channel.get_unsafe(), 2U);
}

namespace {

atl::Vector<atl::String> cached_param_values(PipelineManager& pm, NodeId node_id)
{
    for (const auto& node : pm.get_node_info(1)) {
        if (node.node_id != node_id) {
            continue;
        }
        for (const auto& param : node.params) {
            if (param.name == "offset") {
                return param.values;
            }
        }
    }
    return {};
}

} // namespace

TEST_CASE(pipeline_manager_set_param_without_channel_updates_all_cached_channels)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_params_factory(), link, atl::make_rc<CooperativeExecutor>());
    pm.set_state(ChainState::IDLE, atl::Some(ChainId{1}));
    pm.poll();
    ASSERT_GT(cached_param_values(pm, 10).size(), 1U);

    ASSERT_TRUE(pm.set_param(1, 10, {.name = "offset", .value = "7", .channel = atl::None}));

    const auto values = cached_param_values(pm, 10);
    for (const auto& value : values) {
        ASSERT_TRUE(value == "7");
    }
}

TEST_CASE(pipeline_manager_set_param_with_channel_updates_only_that_cached_channel)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    Pipeline pipeline = create_simple_pipeline();

    PipelineManager pm(pipeline, make_params_factory(), link, atl::make_rc<CooperativeExecutor>());
    pm.set_state(ChainState::IDLE, atl::Some(ChainId{1}));
    pm.poll();
    const auto before = cached_param_values(pm, 10);
    ASSERT_GT(before.size(), 1U);

    ASSERT_TRUE(
        pm.set_param(1, 10, {.name = "offset", .value = "7", .channel = atl::Some(ChannelIndex{1})})
    );

    const auto after = cached_param_values(pm, 10);
    ASSERT_EQ(after.size(), before.size());
    for (size_t ch = 0; ch < after.size(); ++ch) {
        ASSERT_TRUE(after[ch] == (ch == 1 ? atl::String("7") : before[ch]));
    }
}

TEST_CASE(chain_state_names_round_trip)
{
    for (const ChainState state :
         {ChainState::UNLOADED, ChainState::IDLE, ChainState::PAUSED, ChainState::RUNNING}) {
        auto parsed = parse_chain_state(to_cstr(state));
        ASSERT_TRUE(parsed.is_some());
        ASSERT_TRUE(parsed.get_unsafe() == state);
    }
    ASSERT_TRUE(parse_chain_state("Running").is_none());
    ASSERT_TRUE(parse_chain_state("").is_none());
}

// =============================================================================
// ChainSegment node_info Tests
// =============================================================================

TEST_CASE(chain_segment_node_info_reports_nodes_without_params)
{
    auto link = atl::make_rc<LocalLink>();
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto segment = ChainSegment::create(def, make_test_factory(), "", link);

    ASSERT_NOT_NULL(segment.get());

    ASSERT_TRUE(segment->node_info().empty()); // no snapshot before IDLE
    apply_command(*segment, SegmentCommand::Kind::ConfigureAndIdle);
    auto nodes = segment->node_info();
    ASSERT_FALSE(nodes.empty());
    ASSERT_TRUE(nodes[0].params.empty());
}

TEST_CASE(chain_segment_node_info_returns_node_params)
{
    auto link = atl::make_rc<LocalLink>();
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto segment = ChainSegment::create(def, make_params_factory(), "", link);

    ASSERT_NOT_NULL(segment.get());

    ASSERT_TRUE(segment->node_info().empty()); // no snapshot before IDLE
    apply_command(*segment, SegmentCommand::Kind::ConfigureAndIdle);
    auto nodes = segment->node_info();
    ASSERT_FALSE(nodes.empty());
    ASSERT_TRUE(nodes[0].params.size() >= 2);

    bool found_gain = false;
    bool found_offset = false;
    for (const auto& p : nodes[0].params) {
        if (p.name == "gain") {
            found_gain = true;
        }
        if (p.name == "offset") {
            found_offset = true;
        }
    }
    ASSERT_TRUE(found_gain);
    ASSERT_TRUE(found_offset);
}

// =============================================================================
// ChainSegment set_param / has_node Tests
// =============================================================================

TEST_CASE(chain_segment_set_param_command_reaches_node)
{
    auto link = atl::make_rc<LocalLink>();
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto segment = ChainSegment::create(def, make_params_factory(), "", link);
    ASSERT_NOT_NULL(segment.get());
    ASSERT_TRUE(segment->has_node(100));

    segment->post(
        {.kind = SegmentCommand::Kind::SetParam,
         .node = 100,
         .param = {.name = "gain", .value = "99.0"}}
    );
    ASSERT_TRUE(segment->entry_node().get_param("gain", 0) == "default"); // not applied yet
    segment->poll();
    ASSERT_TRUE(segment->entry_node().get_param("gain", 0) == "99.0");
}

TEST_CASE(chain_segment_set_param_survives_reconfigure)
{
    auto link = atl::make_rc<LocalLink>();
    ChainSegmentDefinition def = create_single_node_definition(100, 0);
    def.nodes[0].parameters.push_back({.name = "gain", .value = "1.0"});

    auto segment = ChainSegment::create(def, make_params_factory(), "", link);
    ASSERT_NOT_NULL(segment.get());
    apply_command(*segment, SegmentCommand::Kind::ConfigureAndIdle);
    ASSERT_TRUE(segment->entry_node().get_param("gain", 0) == "1.0");

    apply_command(
        *segment,
        {.kind = SegmentCommand::Kind::SetParam,
         .node = 100,
         .param = {.name = "gain", .value = "99.0"}}
    );
    apply_command(
        *segment,
        {.kind = SegmentCommand::Kind::Configure,
         .config = BufferConfig::deinterleaved<uint32_t>(4, 1)}
    );
    ASSERT_TRUE(segment->entry_node().get_param("gain", 0) == "99.0");
}

namespace {

// Records the params each configure() is given.
class ParamRecordingNode final : public mocks::MockNode
{
public:
    ParamRecordingNode(NodeId id, atl::String name, ParameterValues* configured) :
        MockNode(id, name),
        m_configured(configured)
    {
    }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        m_configured->clear();
        for (const auto& param : params) {
            m_configured->push_back(param);
        }
        return MockNode::configure(atl::move(input), params);
    }

private:
    ParameterValues* m_configured;
};

} // namespace

// A value for every channel replaces an earlier per-channel one, so a
// reconfigure doesn't bring the per-channel value back.
TEST_CASE(chain_segment_set_param_all_channels_replaces_per_channel)
{
    ParameterValues configured;
    NodeFactory factory;
    factory.add<ParamRecordingNode>(100, "R", &configured);
    auto segment = ChainSegment::create(
        create_single_node_definition(100, 0), atl::move(factory), "", atl::make_rc<LocalLink>()
    );
    ASSERT_NOT_NULL(segment.get());
    apply_command(*segment, SegmentCommand::Kind::ConfigureAndIdle);

    const auto set = [&](atl::Option<ChannelIndex> channel, const char* value) {
        apply_command(
            *segment,
            {.kind = SegmentCommand::Kind::SetParam,
             .node = 100,
             .param = {.name = "gain", .value = value, .channel = channel}}
        );
    };
    set(atl::Some<ChannelIndex>(1), "2.0");
    set(atl::None, "0.5");
    apply_command(
        *segment,
        {.kind = SegmentCommand::Kind::Configure,
         .config = BufferConfig::deinterleaved<uint32_t>(4, 2)}
    );

    ASSERT_EQ(configured.size(), size_t{1});
    ASSERT_TRUE(configured[0].channel.is_none());
    ASSERT_TRUE(configured[0].value == "0.5");
}

// A reconfigure replays params in the order they were last set, since one
// param can override another (e.g. a filter type and its coefficients).
TEST_CASE(chain_segment_set_param_replays_in_last_write_order)
{
    ParameterValues configured;
    NodeFactory factory;
    factory.add<ParamRecordingNode>(100, "R", &configured);
    ChainSegmentDefinition def = create_single_node_definition(100, 0);
    def.nodes[0].parameters.push_back({.name = "type", .value = "lowpass"});
    auto segment = ChainSegment::create(def, atl::move(factory), "", atl::make_rc<LocalLink>());
    ASSERT_NOT_NULL(segment.get());
    apply_command(*segment, SegmentCommand::Kind::ConfigureAndIdle);

    const auto set = [&](const char* name, const char* value) {
        apply_command(
            *segment,
            {.kind = SegmentCommand::Kind::SetParam,
             .node = 100,
             .param = {.name = name, .value = value}}
        );
    };
    set("coeffs", "1,0,0");
    set("type", "highpass");
    apply_command(
        *segment,
        {.kind = SegmentCommand::Kind::Configure,
         .config = BufferConfig::deinterleaved<uint32_t>(4, 1)}
    );

    ASSERT_EQ(configured.size(), size_t{2});
    ASSERT_TRUE(configured[0].name == "coeffs");
    ASSERT_TRUE(configured[1].name == "type");
    ASSERT_TRUE(configured[1].value == "highpass");
}

TEST_CASE(chain_segment_has_node_false_for_missing_node)
{
    auto link = atl::make_rc<LocalLink>();
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto segment = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(segment.get());
    ASSERT_FALSE(segment->has_node(9999));
}

// =============================================================================
// ThreadPerTaskExecutor Concurrency Tests
// =============================================================================

namespace {

template<typename F>
bool wait_for(F&& condition, uint32_t timeout_ms = 500)
{
    for (uint32_t elapsed_us = 0; elapsed_us < timeout_ms * 1000; elapsed_us += 500) {
        if (condition()) {
            return true;
        }
        Thread::sleep_us(500);
    }
    return condition();
}

} // namespace

TEST_CASE(threaded_data_delivery_during_poll)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    link->set_deliver_broadcasts_to_listener(false);
    Pipeline pipeline = create_two_host_pipeline();

    auto executor = atl::make_rc<ThreadPerTaskExecutor>();
    HostRuntime runtime(pipeline, make_test_factory(), link, executor);

    ChainSegmentId remote_seg{.host = 1, .chain = 1, .occurrence = 0};

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});

    BufferConfig cfg{
        .elements_per_channel = 16, .element_size = sizeof(uint32_t), .channels_count = 1
    };
    DataMessage config_msg{};
    config_msg.source_host = 0;
    config_msg.dest_host = 1;
    config_msg.dest_segment = remote_seg;
    config_msg.buffer_config = cfg;
    config_msg.data = nullptr;
    send_to(runtime, config_msg);

    runtime.try_advance();

    send_to(runtime, {.command = ControlCommand::START, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    send_to(runtime, {.command = ControlCommand::RESUME, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    // Segment is RUNNING on a real thread; deliver data while poll thread is active.
    uint32_t data_buf[16] = {};
    DataMessage data_msg{};
    data_msg.source_host = 0;
    data_msg.dest_host = 1;
    data_msg.dest_segment = remote_seg;
    data_msg.buffer_config = cfg;
    data_msg.data = reinterpret_cast<uint8_t*>(data_buf);

    // Deliver data several times to stress the poll_lock contention path.
    for (int i = 0; i < 10; i++) {
        send_to(runtime, data_msg);
        Thread::sleep_us(200);
    }

    send_to(runtime, {.command = ControlCommand::UNLOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
}

// =============================================================================
// Factory Validation Tests
// =============================================================================

TEST_CASE(host_runtime_minimal_factory_missing_node_fails_load)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    Pipeline pipeline = create_simple_pipeline(); // needs nodes 10 and 20

    // Factory only has node 10, missing node 20
    NodeFactory f;
    f.add<mocks::MockNode>(10, "MockNode");

    HostRuntime runtime(pipeline, atl::move(f), link, atl::make_rc<CooperativeExecutor>());

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    // LOAD should not have reached IDLE since segment creation failed (missing node 20).
    // No NodeInfo should have been sent.
    ASSERT_TRUE(link->get_sent_node_info_messages().empty());
}

// =============================================================================
// PipelineManager Threading Tests
// =============================================================================

namespace {

// Derives the state its segment is in from the lifecycle hooks it receives.
class StateTrackingNode final : public mocks::MockNode
{
public:
    StateTrackingNode(NodeId id, atl::String name, Atomic<ChainState>* state) :
        MockNode(id, name),
        m_state(state)
    {
    }

    StateTrackingNode(const StateTrackingNode&) = delete;
    StateTrackingNode(StateTrackingNode&&) = delete;
    StateTrackingNode& operator=(const StateTrackingNode&) = delete;
    StateTrackingNode& operator=(StateTrackingNode&&) = delete;

    ~StateTrackingNode() override
    {
        // UNLOADED only if the chain was stepped down to IDLE first; else fail the test.
        m_state->store(
            m_state->load() == ChainState::IDLE ? ChainState::UNLOADED : ChainState::RUNNING
        );
    }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        m_state->store(ChainState::IDLE);
        return MockNode::configure(atl::move(input), params);
    }

    void start() override { m_state->store(ChainState::PAUSED); }

    void resume() override { m_state->store(ChainState::RUNNING); }

    void pause() override { m_state->store(ChainState::PAUSED); }

    void stop() override { m_state->store(ChainState::IDLE); }

    void
    set_param(atl::StringView name, atl::StringView value, atl::Option<ChannelIndex> ch) override
    {
        MockNode::set_param(name, value, ch);
        s_set_params.fetch_add(1);
    }

    static inline Atomic<uint32_t> s_set_params{0};

private:
    Atomic<ChainState>* m_state;
};

// Calls back into the manager from its own poll(): requests RUNNING for another chain.
class ReentrantNode final : public mocks::MockNode
{
public:
    ReentrantNode(NodeId id, atl::String name, PipelineManager** pm, ChainId target) :
        MockNode(id, name),
        m_pm(pm),
        m_target(target)
    {
    }

    void poll() override
    {
        MockNode::poll();
        ASSERT_TRUE((*m_pm)->set_state(ChainState::RUNNING, atl::Some(m_target)));
    }

private:
    PipelineManager** m_pm;
    ChainId m_target;
};

class CountingNode final : public mocks::MockNode
{
public:
    CountingNode(NodeId id, atl::String name, Atomic<uint32_t>* polls) :
        MockNode(id, name),
        m_polls(polls)
    {
    }

    void poll() override
    {
        MockNode::poll();
        m_polls->fetch_add(1);
    }

private:
    Atomic<uint32_t>* m_polls;
};

#ifdef __ZEPHYR__
constexpr int REQUEST_THREADS = 2;
constexpr int REQUESTS_PER_THREAD = 50;
#else
constexpr int REQUEST_THREADS = 4;
constexpr int REQUESTS_PER_THREAD = 500;
#endif

} // namespace

// Requests from several threads while the owner polls: every set_param reaches
// the node, and the chain steps down cleanly at the end.
TEST_CASE(pipeline_manager_concurrent_requests_converge)
{
    Atomic<ChainState> node_state{ChainState::UNLOADED};
    StateTrackingNode::s_set_params.store(0);

    NodeFactory factory;
    factory.add<StateTrackingNode>(10, "Tracked", &node_state);
    Pipeline pipeline{};
    ChainDefinition chain{};
    chain.id = 1;
    chain.nodes.push_back(make_node(10, 0));
    pipeline.chains.push_back(chain);

    PipelineManager pm(
        pipeline, atl::move(factory), atl::make_rc<LocalLink>(), atl::make_rc<CooperativeExecutor>()
    );
    ASSERT_TRUE(pm.set_state(ChainState::IDLE, atl::Some(ChainId{1})));
    pm.poll();
    ASSERT_EQ(node_state.load(), ChainState::IDLE);

    Atomic<int> done{0};
    atl::Vector<JoinHandle<void>> threads;
    for (int t = 0; t < REQUEST_THREADS; ++t) {
        threads.push_back(Thread::spawn([&pm, &done, t]() {
            constexpr ChainState states[] = {
                ChainState::IDLE, ChainState::PAUSED, ChainState::RUNNING
            };
            for (int i = 0; i < REQUESTS_PER_THREAD; ++i) {
                ASSERT_TRUE(pm.set_state(states[(t + i) % 3], atl::Some(ChainId{1})));
                ASSERT_TRUE(pm.set_param(1, 10, {.name = "gain", .value = "1"}));
            }
            done.fetch_add(1);
        }));
    }
    while (done.load() < REQUEST_THREADS) {
        pm.poll();
    }
    for (auto& h : threads) {
        h.join();
    }
    // The threads never ask for UNLOADED, so the chain only gets there once
    // every queued step before it has been applied.
    ASSERT_TRUE(pm.set_state(ChainState::UNLOADED, atl::Some(ChainId{1})));
    ASSERT_TRUE(wait_for(
        [&] {
            pm.poll();
            return node_state.load() == ChainState::UNLOADED;
        },
        5000
    ));
    ASSERT_EQ(
        StateTrackingNode::s_set_params.load(),
        static_cast<uint32_t>(REQUEST_THREADS * REQUESTS_PER_THREAD)
    );
}

// A node asking for another (unloaded) chain from inside its own poll() used to
// re-enter the executor while it iterated its tasks, deadlocking on POSIX.
static void run_reentrant_set_state(const atl::RcPtr<TaskExecutor>& executor)
{
    PipelineManager* pm_slot = nullptr;
    Atomic<uint32_t> chain2_polls{0};

    NodeFactory factory;
    factory.add<ReentrantNode>(10, "Reentrant", &pm_slot, ChainId{2});
    factory.add<CountingNode>(20, "Counting", &chain2_polls);

    PipelineManager pm(
        create_two_chain_pipeline(), atl::move(factory), atl::make_rc<LocalLink>(), executor
    );
    pm_slot = &pm;

    ASSERT_TRUE(pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));
    const uint64_t deadline = ::testing::monotonic_ms() + 2000;
    while (chain2_polls.load() == 0 && ::testing::monotonic_ms() < deadline) {
        pm.poll();
        Thread::sleep_us(100);
    }
    ASSERT_GT(chain2_polls.load(), 0U);
    ASSERT_EQ(pm.get_chain_state(2).get_unsafe(), ChainState::RUNNING);
}

TEST_CASE(pipeline_manager_set_state_from_node_poll_cooperative)
{
    run_reentrant_set_state(atl::make_rc<CooperativeExecutor>());
}

TEST_CASE(pipeline_manager_set_state_from_node_poll_thread_per_task)
{
    run_reentrant_set_state(atl::make_rc<ThreadPerTaskExecutor>());
}

// The observer runs outside the cache lock, so it can read the cache back.
TEST_CASE(pipeline_manager_observer_can_call_get_node_info)
{
    auto link = atl::make_rc<LocalLink>();
    PipelineManager pm(
        create_simple_pipeline(), make_test_factory(), link, atl::make_rc<CooperativeExecutor>()
    );

    size_t seen = 0;
    int calls = 0;
    pm.set_node_info_observer([&](const NodeInfoMessage& msg) {
        seen = pm.get_node_info(msg.chain_id).size();
        ++calls;
    });

    ASSERT_TRUE(pm.set_state(ChainState::IDLE, atl::Some(ChainId{1})));
    pm.poll();

    ASSERT_EQ(calls, 1);
    ASSERT_EQ(seen, 2U);
}

TEST_CASE(pipeline_manager_init_tap_records_tap_node)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    PipelineManager pm(
        create_simple_pipeline(), make_test_factory(), link, atl::make_rc<CooperativeExecutor>()
    );
    ASSERT_TRUE(pm.get_tap_node_id().is_none());

    pm.init_tap(99);
    ASSERT_TRUE(pm.get_tap_node_id().is_some());
    ASSERT_EQ(pm.get_tap_node_id().get_unsafe(), 99U);

    pm.init_tap(98); // ignored
    ASSERT_EQ(pm.get_tap_node_id().get_unsafe(), 99U);
}

// Requests are applied on the next poll(), but reads see them immediately.
TEST_CASE(pipeline_manager_requests_apply_on_next_poll)
{
    PipelineManagerFixture fixture;
    ASSERT_TRUE(fixture.pm.set_state(ChainState::RUNNING, atl::Some(ChainId{1})));

    ASSERT_EQ(fixture.pm.get_chain_state(1).get_unsafe(), ChainState::RUNNING);
    ASSERT_TRUE(fixture.link->get_sent_control_messages().empty());

    fixture.pm.poll();
    ASSERT_EQ(fixture.link->get_sent_control_messages().size(), 3U);
}

// =============================================================================
// Segment Inbox Tests (ThreadPerTaskExecutor)
// =============================================================================

namespace {

struct HookCounts
{
    Atomic<int> start{0};
    Atomic<int> stop{0};
    Atomic<int> pause{0};
    Atomic<int> resume{0};
    Atomic<int> set_param{0};
    Atomic<int> destroyed{0};
    Atomic<int> stops_before_first_destroy{-1};
};

class HookCountingNode final : public mocks::MockNode
{
public:
    HookCountingNode(NodeId id, atl::String name, HookCounts* counts) :
        MockNode(id, name),
        m_counts(counts)
    {
    }

    HookCountingNode(const HookCountingNode&) = delete;
    HookCountingNode(HookCountingNode&&) = delete;
    HookCountingNode& operator=(const HookCountingNode&) = delete;
    HookCountingNode& operator=(HookCountingNode&&) = delete;

    ~HookCountingNode() override
    {
        int unset = -1;
        m_counts->stops_before_first_destroy.compare_exchange_strong(unset, m_counts->stop.load());
        m_counts->destroyed.fetch_add(1);
    }

    void start() override { m_counts->start.fetch_add(1); }

    void stop() override { m_counts->stop.fetch_add(1); }

    void pause() override { m_counts->pause.fetch_add(1); }

    void resume() override { m_counts->resume.fetch_add(1); }

    void
    set_param(atl::StringView name, atl::StringView value, atl::Option<ChannelIndex> ch) override
    {
        MockNode::set_param(name, value, ch);
        m_counts->set_param.fetch_add(1);
    }

private:
    HookCounts* m_counts;
};

NodeFactory make_hook_factory(HookCounts* counts)
{
    NodeFactory f;
    f.add<HookCountingNode>(10, "A", counts);
    f.add<HookCountingNode>(20, "B", counts);
    return f;
}

void send_all(const HostRuntime& runtime, const atl::Vector<ControlCommand>& commands)
{
    for (const auto cmd : commands) {
        send_to(runtime, {.command = cmd, .chain_id = atl::Some(ChainId{1})});
    }
}

} // namespace

// Downward commands complete only once the segment has stepped down, so a
// PAUSE, STOP, UNLOAD burst still runs every node hook before the nodes go.
TEST_CASE(threaded_pause_stop_unload_runs_hooks)
{
    HookCounts counts;
    HostRuntime runtime(
        create_simple_pipeline(),
        make_hook_factory(&counts),
        atl::make_rc<LocalLink>(),
        atl::make_rc<ThreadPerTaskExecutor>()
    );

    send_all(runtime, {ControlCommand::LOAD, ControlCommand::START, ControlCommand::RESUME});
    ASSERT_TRUE(wait_for(
        [&] {
            runtime.try_advance();
            return counts.resume.load() == 2;
        },
        2000
    ));
    ASSERT_EQ(counts.start.load(), 2);

    send_all(runtime, {ControlCommand::PAUSE, ControlCommand::STOP, ControlCommand::UNLOAD});
    ASSERT_TRUE(wait_for(
        [&] {
            runtime.try_advance();
            return counts.destroyed.load() == 2;
        },
        2000
    ));
    ASSERT_EQ(counts.pause.load(), 2);
    ASSERT_EQ(counts.stop.load(), 2);
    ASSERT_EQ(counts.stops_before_first_destroy.load(), 2);
}

// Set-param messages arriving while the segment polls on its own thread are
// all applied there.
TEST_CASE(threaded_set_param_during_poll)
{
    HookCounts counts;
    HostRuntime runtime(
        create_simple_pipeline(),
        make_hook_factory(&counts),
        atl::make_rc<LocalLink>(),
        atl::make_rc<ThreadPerTaskExecutor>()
    );
    send_all(runtime, {ControlCommand::LOAD, ControlCommand::START, ControlCommand::RESUME});
    ASSERT_TRUE(wait_for(
        [&] {
            runtime.try_advance();
            return counts.resume.load() == 2;
        },
        2000
    ));

    SetParamMessage msg{};
    msg.dest_host = 0;
    msg.chain_id = 1;
    msg.node_id = 10;
    msg.param.name = "gain";
    msg.param.value = "7.0";
    for (int i = 0; i < 20; i++) {
        send_to(runtime, msg);
        Thread::sleep_us(100);
    }
    ASSERT_TRUE(wait_for([&] { return counts.set_param.load() == 20; }, 2000));

    send_all(runtime, {ControlCommand::PAUSE, ControlCommand::STOP, ControlCommand::UNLOAD});
    ASSERT_TRUE(wait_for(
        [&] {
            runtime.try_advance();
            return counts.destroyed.load() == 2;
        },
        2000
    ));
}

namespace {

struct ConfigureLog
{
    int count = 0;
    BufferConfig last{};
};

class ConfigRecordingNode final : public mocks::MockNode
{
public:
    ConfigRecordingNode(NodeId id, atl::String name, ConfigureLog* log) :
        MockNode(id, name),
        m_log(log)
    {
    }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        m_log->count++;
        if (input) {
            m_log->last = input->get_cfg();
        }
        return MockNode::configure(atl::move(input), params);
    }

private:
    ConfigureLog* m_log;
};

} // namespace

// Configs that overtake the LOAD collapse into the latest, so an upstream
// that keeps reconfiguring doesn't grow the stash.
TEST_CASE(host_runtime_configs_before_load_keep_latest)
{
    ConfigureLog log;
    NodeFactory factory;
    factory.add<ConfigRecordingNode>(30, "C", &log);
    factory.add<mocks::MockNode>(40, "D");
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    link->set_deliver_broadcasts_to_listener(false);
    HostRuntime runtime(
        create_two_host_pipeline(), atl::move(factory), link, atl::make_rc<CooperativeExecutor>()
    );

    const BufferConfig latest = BufferConfig::deinterleaved<uint32_t>(32);
    const BufferConfig configs[] = {BufferConfig::deinterleaved<uint32_t>(16), latest};
    for (const BufferConfig& config : configs) {
        DataMessage config_msg{};
        config_msg.source_host = 0;
        config_msg.dest_host = 1;
        config_msg.dest_segment = ChainSegmentId{.host = 1, .chain = 1, .occurrence = 0};
        config_msg.buffer_config = config;
        config_msg.data = nullptr;
        send_to(runtime, config_msg);
    }

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();

    ASSERT_EQ(log.count, 1);
    ASSERT_TRUE(log.last == latest);
}

namespace {

// Polls a task only when the test asks, so segments can be stepped one at a time.
class ManualExecutor final : public TaskExecutor
{
public:
    [[nodiscard]] Task submit(atl::Function<void()> poll_fn) override
    {
        m_tasks.push_back(atl::move(poll_fn));
        m_stopped.push_back(false);
        return {.id = m_tasks.size()};
    }

    void stop(TaskId task_id) override { m_stopped[task_id - 1] = true; }

    void poll(TaskId task_id)
    {
        if (!m_stopped[task_id - 1]) {
            m_tasks[task_id - 1]();
        }
    }

    void poll_all()
    {
        for (TaskId id = 1; id <= m_tasks.size(); ++id) {
            poll(id);
        }
    }

private:
    atl::Vector<atl::Function<void()>> m_tasks;
    atl::Vector<bool> m_stopped;
};

} // namespace

// A downward command completes only once every segment has stepped down: the
// command queued behind it must not reach a segment that is still stepping.
TEST_CASE(host_runtime_stop_waits_for_every_segment)
{
    Atomic<ChainState> state_a{ChainState::UNLOADED};
    Atomic<ChainState> state_b{ChainState::UNLOADED};
    NodeFactory factory;
    factory.add<StateTrackingNode>(10, "A", &state_a);
    factory.add<mocks::MockNode>(20, "Remote");
    factory.add<StateTrackingNode>(30, "B", &state_b);

    // Host 0 -> host 1 -> host 0: two local segments in one chain.
    Pipeline pipeline{};
    ChainDefinition chain{};
    chain.id = 1;
    chain.nodes.push_back(make_node(10, 0));
    chain.nodes.push_back(make_node(20, 1));
    chain.nodes.push_back(make_node(30, 0));
    pipeline.chains.push_back(chain);

    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<ManualExecutor>();
    HostRuntime runtime(pipeline, atl::move(factory), link, executor);

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
    DataMessage config_msg{};
    config_msg.source_host = 1;
    config_msg.dest_host = 0;
    config_msg.dest_segment = ChainSegmentId{.host = 0, .chain = 1, .occurrence = 1};
    config_msg.buffer_config = BufferConfig::deinterleaved<uint32_t>(16);
    send_to(runtime, config_msg);
    send_all(runtime, {ControlCommand::START, ControlCommand::RESUME});
    for (int i = 0; i < 10; ++i) {
        executor->poll_all();
        runtime.try_advance();
    }
    ASSERT_EQ(state_a.load(), ChainState::RUNNING);
    ASSERT_EQ(state_b.load(), ChainState::RUNNING);

    send_all(runtime, {ControlCommand::STOP, ControlCommand::START});
    runtime.try_advance(); // dispatches STOP
    executor->poll(1);
    ASSERT_EQ(state_a.load(), ChainState::IDLE);
    runtime.try_advance(); // B still RUNNING: STOP stays active
    executor->poll(2);
    ASSERT_EQ(state_b.load(), ChainState::IDLE); // not stopped and restarted in one poll

    runtime.try_advance(); // STOP done, START dispatched
    executor->poll_all();
    ASSERT_EQ(state_a.load(), ChainState::PAUSED);
    ASSERT_EQ(state_b.load(), ChainState::PAUSED);

    send_to(runtime, {.command = ControlCommand::UNLOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance();
}

// With a poll interval no test waits out, only notifications wake a segment:
// commands and data blocks must each reach it promptly.
TEST_CASE(threaded_segment_wakes_on_command_and_data)
{
    constexpr uint32_t NEVER_US = 10000000;
    Atomic<uint32_t> polls{0};
    NodeFactory factory;
    factory.add<CountingNode>(30, "A", &polls);
    factory.add<CountingNode>(40, "B", &polls);

    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    link->set_deliver_broadcasts_to_listener(false);
    HostRuntime runtime(
        create_two_host_pipeline(),
        atl::move(factory),
        link,
        atl::make_rc<ThreadPerTaskExecutor>(
            ThreadPerTaskExecutor::Config{.poll_interval_us = NEVER_US}
        )
    );

    const ChainSegmentId segment{.host = 1, .chain = 1, .occurrence = 0};
    const BufferConfig cfg = BufferConfig::deinterleaved<uint32_t>(16);
    DataMessage msg{};
    msg.source_host = 0;
    msg.dest_host = 1;
    msg.dest_segment = segment;
    msg.buffer_config = cfg;

    send_to(runtime, {.command = ControlCommand::LOAD, .chain_id = atl::Some(ChainId{1})});
    send_to(runtime, msg); // config only
    send_all(runtime, {ControlCommand::START, ControlCommand::RESUME});
    ASSERT_TRUE(wait_for([&] {
        runtime.try_advance();
        return polls.load() > 0;
    }));

    Thread::sleep_ms(20); // let the last wake-up finish
    const uint32_t before = polls.load();
    uint32_t data[16] = {};
    msg.data = reinterpret_cast<uint8_t*>(data);
    send_to(runtime, msg);
    ASSERT_TRUE(wait_for([&] { return polls.load() > before; }));

    send_to(runtime, {.command = ControlCommand::UNLOAD, .chain_id = atl::Some(ChainId{1})});
    runtime.try_advance(); // stop() must not wait out the interval either
}
