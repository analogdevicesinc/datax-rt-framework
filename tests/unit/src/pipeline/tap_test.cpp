/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "core/chain_segment.hpp"
#include "core/cooperative_executor.hpp"
#include "core/host_runtime.hpp"
#include "core/link_messages.hpp"
#include "core/local_link.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_manager.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"
#include "mock_message_link.hpp"
#include "modules/thread_per_task_executor.hpp"
#include "test_helpers.hpp"

using namespace ADI::dxrt;
using namespace ADI::dxrt::testing;

// =============================================================================
// ChainSegment TAP Unit Tests
// =============================================================================

TEST_CASE(chain_segment_poll_sends_tap_data_when_tapped)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    apply_command(
        *seg,
        {.kind = SegmentCommand::Kind::SetTap,
         .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
    );
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    link->clear_recorded_messages();
    seg->poll();

    auto sent = link->get_sent_data_messages();
    bool tap_data_sent = false;
    for (const auto& msg : sent) {
        if (msg.dest_segment == tap_seg) {
            tap_data_sent = true;
            break;
        }
    }
    ASSERT_TRUE(tap_data_sent);
}

TEST_CASE(chain_segment_poll_no_tap_data_when_not_tapped)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    link->clear_recorded_messages();
    seg->poll();

    auto sent = link->get_sent_data_messages();
    for (const auto& msg : sent) {
        ASSERT_NE(msg.dest_segment, tap_seg);
    }
}

TEST_CASE(chain_segment_clear_tap_stops_sending_tap_data)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    apply_command(
        *seg,
        {.kind = SegmentCommand::Kind::SetTap,
         .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
    );
    apply_command(*seg, {.kind = SegmentCommand::Kind::SetTap, .tap = atl::None});

    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    link->clear_recorded_messages();
    seg->poll();

    auto sent = link->get_sent_data_messages();
    for (const auto& msg : sent) {
        ASSERT_NE(msg.dest_segment, tap_seg);
    }
}

TEST_CASE(chain_segment_tap_data_contains_correct_destination)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(5);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    apply_command(
        *seg,
        {.kind = SegmentCommand::Kind::SetTap,
         .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
    );
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    link->clear_recorded_messages();
    seg->poll();

    auto sent = link->get_sent_data_messages();
    bool found = false;
    for (const auto& msg : sent) {
        if (msg.dest_segment == tap_seg) {
            ASSERT_EQ(msg.dest_host, 5U);
            ASSERT_NOT_NULL(msg.data);
            found = true;
            break;
        }
    }
    ASSERT_TRUE(found);
}

// =============================================================================
// Tap Segment Receives Data (ChainSegment level)
// =============================================================================

namespace {

// A tap segment as HostRuntime::create_tap_segment() makes it: RUNNING from the start.
atl::UniquePtr<ChainSegment> make_running_tap_segment(const atl::RcPtr<MessageLink>& link)
{
    ChainSegmentDefinition def{};
    def.id = ChainSegmentId::make_tap(0);
    def.nodes.push_back(make_node(99, 0));
    def.upstream = atl::None;
    def.downstream = atl::None;

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    if (seg != nullptr) {
        apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);
        apply_command(*seg, SegmentCommand::Kind::Start);
        apply_command(*seg, SegmentCommand::Kind::Resume);
    }
    return seg;
}

} // namespace

TEST_CASE(chain_segment_set_tap_sends_config_to_tap_segment)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);
    link->clear_recorded_messages();

    apply_command(
        *seg,
        {.kind = SegmentCommand::Kind::SetTap,
         .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
    );

    auto sent = link->get_sent_data_messages();
    ASSERT_EQ(sent.size(), 1U);
    ASSERT_TRUE(sent[0].dest_segment == tap_seg);
    ASSERT_NULL(sent[0].data);
    ASSERT_TRUE(sent[0].buffer_config == seg->entry_node().get_output()->get_cfg());
}

TEST_CASE(tap_segment_stays_running_when_reconfigured_by_data)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    auto seg = make_running_tap_segment(link);
    ASSERT_NOT_NULL(seg.get());
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);

    // A block whose config differs reconfigures the segment, keeping its state.
    uint32_t test_data[] = {1, 2, 3, 4};
    BufferConfig config = BufferConfig::deinterleaved<uint32_t>(4, 1);
    seg->deliver(config, reinterpret_cast<uint8_t*>(test_data));
    seg->poll();

    ASSERT_EQ(seg->state(), SegmentState::RUNNING);
}

TEST_CASE(tap_segment_handles_repeated_data_without_reconfigure)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    auto seg = make_running_tap_segment(link);
    ASSERT_NOT_NULL(seg.get());

    uint32_t test_data[] = {10, 20, 30, 40};
    BufferConfig config = BufferConfig::deinterleaved<uint32_t>(4, 1);
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = config});
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);
    auto& node = static_cast<mocks::MockNode&>(seg->entry_node());
    const int stops_before = node.stop_count(); // a reconfigure stops the node

    for (int i = 0; i < 5; i++) {
        seg->poll();
        seg->deliver(config, reinterpret_cast<uint8_t*>(test_data));
        seg->poll();
    }
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);
    ASSERT_EQ(node.stop_count(), stops_before);
}

// =============================================================================
// TapMessage Tests
// =============================================================================

TEST_CASE(tap_message_can_be_created_with_tap_config)
{
    ChainSegmentId seg_id{.host = 1, .chain = 1, .occurrence = 0};
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    TapMessage msg{
        .dest_host = 1,
        .tapped_segment = seg_id,
        .tap = atl::Some(TapConfig{.node_id = 100, .segment = tap_seg})
    };

    ASSERT_EQ(msg.dest_host, 1U);
    ASSERT_EQ(msg.tapped_segment, seg_id);
    ASSERT_TRUE(msg.tap.is_some());
    ASSERT_EQ(msg.tap.get_unsafe().node_id, 100U);
    ASSERT_EQ(msg.tap.get_unsafe().segment, tap_seg);
}

TEST_CASE(tap_message_can_be_created_without_tap_config)
{
    ChainSegmentId seg_id{.host = 1, .chain = 1, .occurrence = 0};

    TapMessage msg{.dest_host = 1, .tapped_segment = seg_id, .tap = atl::None};

    ASSERT_TRUE(msg.tap.is_none());
}

TEST_CASE(tap_chain_id_is_reserved)
{
    ASSERT_EQ(ChainSegmentId::TAP_CHAIN_ID, 0xFFU);
}

// =============================================================================
// PipelineManager TAP API Tests
// =============================================================================

TEST_CASE(pipeline_manager_set_tap_sends_tap_message)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));
    link->clear_recorded_messages();

    bool result = pm.set_tap(1, 10);
    pm.poll();

    ASSERT_TRUE(result);
    auto tap_msgs = link->get_sent_tap_messages();
    ASSERT_EQ(tap_msgs.size(), 1U);
    ASSERT_EQ(tap_msgs[0].dest_host, 0U);
    ASSERT_TRUE(tap_msgs[0].tap.is_some());
    ASSERT_EQ(tap_msgs[0].tap.get_unsafe().node_id, 10U);
    ASSERT_EQ(tap_msgs[0].tap.get_unsafe().segment, tap_seg);
}

TEST_CASE(pipeline_manager_clear_tap_sends_none_node_id)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    pm.set_tap(1, 10);
    pm.poll();
    link->clear_recorded_messages();

    bool result = pm.clear_tap();
    pm.poll();

    ASSERT_TRUE(result);
    auto tap_msgs = link->get_sent_tap_messages();
    ASSERT_EQ(tap_msgs.size(), 1U);
    ASSERT_TRUE(tap_msgs[0].tap.is_none());
}

TEST_CASE(pipeline_manager_clear_tap_when_no_tap_returns_true)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);

    bool result = pm.clear_tap();
    pm.poll();

    ASSERT_TRUE(result);
    ASSERT_TRUE(link->get_sent_tap_messages().empty());
}

TEST_CASE(pipeline_manager_set_tap_clears_previous_tap)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    pm.set_tap(1, 10);
    pm.poll();
    link->clear_recorded_messages();

    pm.set_tap(1, 20);
    pm.poll();

    auto tap_msgs = link->get_sent_tap_messages();
    ASSERT_EQ(tap_msgs.size(), 2U);
    ASSERT_TRUE(tap_msgs[0].tap.is_none());
    ASSERT_TRUE(tap_msgs[1].tap.is_some());
    ASSERT_EQ(tap_msgs[1].tap.get_unsafe().node_id, 20U);
}

TEST_CASE(pipeline_manager_get_active_tap_reports_requested_tap)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));
    ASSERT_TRUE(pm.get_active_tap().is_none());

    // Reported before poll() applies it
    pm.set_tap(1, 20);
    auto tap = pm.get_active_tap();
    ASSERT_TRUE(tap.is_some());
    ASSERT_EQ(tap.get_unsafe().first, 1U);
    ASSERT_EQ(tap.get_unsafe().second, 20U);

    pm.clear_tap();
    ASSERT_TRUE(pm.get_active_tap().is_none());
}

TEST_CASE(pipeline_manager_set_tap_invalid_chain_returns_false)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);

    bool result = pm.set_tap(99, 10);
    pm.poll();

    ASSERT_FALSE(result);
}

TEST_CASE(pipeline_manager_set_tap_without_tap_node_returns_false)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);

    ASSERT_FALSE(pm.set_tap(1, 10));
    pm.poll();

    ASSERT_TRUE(pm.get_active_tap().is_none());
    ASSERT_TRUE(link->get_sent_tap_messages().empty());
}

// =============================================================================
// HostRuntime Tap Segment Tests
// =============================================================================

TEST_CASE(host_runtime_create_tap_segment_via_pipeline_manager)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(false);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    // init_tap calls create_tap_segment internally; verify tap API works
    ASSERT_TRUE(pm.set_tap(1, 10));
}

TEST_CASE(host_runtime_tap_segment_receives_data)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    auto executor = atl::make_rc<CooperativeExecutor>();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    uint32_t test_data[] = {1, 2, 3, 4};
    BufferConfig config = BufferConfig::deinterleaved<uint32_t>(4, 1);
    DataMessage data_msg{
        .source_host = 0,
        .dest_host = 0,
        .dest_segment = tap_seg,
        .buffer_config = config,
        .data = reinterpret_cast<uint8_t*>(test_data)
    };

    link->deliver_data_message_now(data_msg);
    executor->run_pending();
}

TEST_CASE(host_runtime_tap_segment_handles_repeated_delivery)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    auto executor = atl::make_rc<CooperativeExecutor>();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    uint32_t test_data[] = {10, 20, 30, 40};
    BufferConfig config = BufferConfig::deinterleaved<uint32_t>(4, 1);
    DataMessage data_msg{
        .source_host = 0,
        .dest_host = 0,
        .dest_segment = tap_seg,
        .buffer_config = config,
        .data = reinterpret_cast<uint8_t*>(test_data)
    };

    for (int i = 0; i < 10; i++) {
        link->deliver_data_message_now(data_msg);
        executor->run_pending();
    }
}

TEST_CASE(tap_segment_excluded_from_chain_state_checks)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    link->set_deliver_broadcasts_to_listener(true);
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    pm.set_state(ChainState::RUNNING);
    for (int i = 0; i < 5; i++) {
        pm.poll();
    }
}

// =============================================================================
// Integration Test — LocalLink end-to-end
// =============================================================================

TEST_CASE(local_link_delivers_tap_data_end_to_end)
{
    auto link = atl::make_rc<LocalLink>();
    auto executor = atl::make_rc<CooperativeExecutor>();

    Pipeline pipeline = create_simple_pipeline();
    PipelineManager pm(pipeline, make_test_factory(), link, executor);
    pm.init_tap(static_cast<NodeId>(99));

    // Bring pipeline to RUNNING
    pm.set_state(ChainState::RUNNING);
    for (int i = 0; i < 5; i++) {
        pm.poll();
    }

    // Set tap on first node — LocalLink delivers DataMessages
    // synchronously from the tapped segment to the tap segment.
    pm.set_tap(1, 10);
    pm.poll();

    // Poll enough for data to flow: set_tap sends the tap segment its config,
    // then source fills → tap sends → link delivers → tap segment processes data.
    for (int i = 0; i < 10; i++) {
        pm.poll();
    }

    // Clear and re-tap a different node — verifies reconfigure path
    pm.clear_tap();
    pm.poll();
    pm.set_tap(1, 20);
    pm.poll();

    for (int i = 0; i < 10; i++) {
        pm.poll();
    }
}

// =============================================================================
// ThreadPerTaskExecutor Tap Concurrency Tests
// =============================================================================

TEST_CASE(threaded_tap_data_sent_during_poll)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();
    ChainSegmentId tap_seg = ChainSegmentId::make_tap(0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    apply_command(
        *seg,
        {.kind = SegmentCommand::Kind::SetTap,
         .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
    );
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);

    // Submit the segment's poll to a real thread.
    auto executor = atl::make_rc<ThreadPerTaskExecutor>();
    ChainSegment* seg_ptr = seg.get();
    const auto task = executor->submit([seg_ptr]() { return seg_ptr->poll(); });

    // While the poll thread is running, post set_tap from this thread: the
    // poll thread applies it, so the tap is never touched concurrently.
    for (int i = 0; i < 20; i++) {
        seg->post(
            {.kind = SegmentCommand::Kind::SetTap,
             .tap = atl::Some(TapConfig{.node_id = 101, .segment = tap_seg})}
        );
        Thread::sleep_us(200);
    }

    // Let it poll a bit more
    Thread::sleep_ms(5);

    executor->stop(task.id);

    auto sent = link->get_sent_data_messages();
    bool tap_data_sent = false;
    for (const auto& msg : sent) {
        if (msg.dest_segment == tap_seg) {
            tap_data_sent = true;
            break;
        }
    }
    ASSERT_TRUE(tap_data_sent);
}
