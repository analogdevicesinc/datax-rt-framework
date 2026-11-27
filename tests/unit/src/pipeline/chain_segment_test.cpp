/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "core/chain_segment.hpp"

#include "atl/function.hpp"
#include "atl/utility.hpp"
#include "core/link_messages.hpp"
#include "core/node_factory.hpp"
#include "framework/test_entry.hpp"
#include "mock_message_link.hpp"
#include "test_helpers.hpp"

using namespace ADI::dxrt;
using namespace ADI::dxrt::testing;

// =============================================================================
// Construction Tests
// =============================================================================

TEST_CASE(chain_segment_first_segment_starts_idle)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    ASSERT_EQ(seg->state(), SegmentState::IDLE);
}

TEST_CASE(chain_segment_with_upstream_starts_loaded)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);

    ASSERT_NOT_NULL(seg.get());
    ASSERT_EQ(seg->state(), SegmentState::LOADED);
}

TEST_CASE(chain_segment_stores_chain_id)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_single_node_definition(100, 0, 5);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);

    ASSERT_NOT_NULL(seg.get());
    ASSERT_EQ(seg->chain_id(), 5U);
}

TEST_CASE(chain_segment_entry_exit_nodes_accessible)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_multi_node_definition();

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);

    ASSERT_NOT_NULL(seg.get());
    ASSERT_EQ(seg->entry_node().get_id(), 100U);
    ASSERT_EQ(seg->exit_node().get_id(), 102U);
}

TEST_CASE(chain_segment_empty_definition_returns_nullptr)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def{};
    def.id = ChainSegmentId{.host = 0, .chain = 1, .occurrence = 0};

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);

    ASSERT_NULL(seg.get());
}

// =============================================================================
// State Machine Tests
// =============================================================================

TEST_CASE(chain_segment_full_state_machine)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentDefinition def = create_single_node_definition(100, 0);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    ASSERT_EQ(seg->state(), SegmentState::IDLE);

    apply_command(*seg, SegmentCommand::Kind::Start);
    ASSERT_EQ(seg->state(), SegmentState::PAUSED);

    apply_command(*seg, SegmentCommand::Kind::Resume);
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);

    apply_command(*seg, SegmentCommand::Kind::Pause);
    ASSERT_EQ(seg->state(), SegmentState::PAUSED);

    apply_command(*seg, SegmentCommand::Kind::Resume);
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);

    apply_command(*seg, SegmentCommand::Kind::Stop);
    ASSERT_EQ(seg->state(), SegmentState::IDLE);

    apply_command(*seg, SegmentCommand::Kind::Start);
    ASSERT_EQ(seg->state(), SegmentState::PAUSED);

    apply_command(*seg, SegmentCommand::Kind::Stop);
    ASSERT_EQ(seg->state(), SegmentState::IDLE);
}

// =============================================================================
// Config Propagation Tests
// =============================================================================

TEST_CASE(chain_segment_first_segment_sends_config_downstream)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentId downstream_seg{.host = 1, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_downstream(downstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    auto sent = link->get_sent_data_messages();
    ASSERT_EQ(sent.size(), 1U);
    ASSERT_EQ(sent[0].dest_host, 1U);
    ASSERT_EQ(sent[0].dest_segment, downstream_seg);
    ASSERT_NULL(sent[0].data);
}

TEST_CASE(chain_segment_receive_config_transitions_to_idle)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_EQ(seg->state(), SegmentState::LOADED);

    BufferConfig cfg{
        .elements_per_channel = 16, .element_size = sizeof(uint32_t), .channels_count = 1
    };
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = cfg});
    ASSERT_EQ(seg->state(), SegmentState::IDLE);
}

// =============================================================================
// Data Flow Tests
// =============================================================================

TEST_CASE(chain_segment_poll_sends_data_downstream)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentId downstream_seg{.host = 1, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_downstream(downstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    apply_command(*seg, SegmentCommand::Kind::ConfigureAndIdle);

    // Must be RUNNING for poll() to send data
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    link->clear_recorded_messages();

    auto output = seg->exit_node().get_output();
    if (output != nullptr) {
        output->mark_filled();
        seg->poll();

        auto sent = link->get_sent_data_messages();
        ASSERT_EQ(sent.size(), 1U);
        ASSERT_EQ(sent[0].source_host, 0U);
        ASSERT_EQ(sent[0].dest_host, 1U);
        ASSERT_EQ(sent[0].dest_segment, downstream_seg);
    }
}

// =============================================================================
// Remote Endpoint Tests
// =============================================================================

TEST_CASE(chain_segment_remote_input_reflects_definition)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(0);
    ChainSegmentId downstream_seg{.host = 1, .chain = 1, .occurrence = 0};
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};

    ChainSegmentDefinition def1 = create_single_node_definition(100, 0);
    auto seg1 = ChainSegment::create(def1, make_test_factory(), "", link);
    ASSERT_FALSE(seg1->has_remote_input());

    ChainSegmentDefinition def2 = create_definition_with_downstream(downstream_seg);
    auto seg2 = ChainSegment::create(def2, make_test_factory(), "", link);
    ASSERT_FALSE(seg2->has_remote_input());

    ChainSegmentDefinition def3 = create_definition_with_upstream(upstream_seg);
    auto seg3 = ChainSegment::create(def3, make_test_factory(), "", link);
    ASSERT_TRUE(seg3->has_remote_input());
}

// =============================================================================
// Input Slot Tests
// =============================================================================

namespace {

// Records the first sample of each input block, once allowed to consume.
class ConsumingNode final : public mocks::MockNode
{
public:
    using MockNode::MockNode;

    void poll() override
    {
        auto input = get_input();
        if (!m_consume || input == nullptr || !input->is_filled()) {
            return;
        }
        m_seen.push_back(*reinterpret_cast<uint32_t*>(input->data()));
        input->mark_empty();
    }

    void set_consume(bool consume) { m_consume = consume; }

    [[nodiscard]] const atl::Vector<uint32_t>& seen() const { return m_seen; }

private:
    bool m_consume = false;
    atl::Vector<uint32_t> m_seen;
};

} // namespace

// A block delivered while the node still holds the previous one waits in the
// slot; the newest such block wins.
TEST_CASE(chain_segment_held_input_keeps_newest_block)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);
    NodeFactory factory;
    factory.add<ConsumingNode>(200, "Consuming");

    auto seg = ChainSegment::create(def, factory, "", link);
    ASSERT_NOT_NULL(seg.get());
    auto& node = static_cast<ConsumingNode&>(seg->entry_node());

    BufferConfig cfg = BufferConfig::deinterleaved<uint32_t>(4, 1);
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = cfg});
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);

    uint32_t data1[] = {1, 2, 3, 4};
    uint32_t data2[] = {10, 20, 30, 40};
    uint32_t data3[] = {100, 200, 300, 400};
    seg->deliver(cfg, reinterpret_cast<uint8_t*>(data1));
    seg->poll(); // node holds block 1
    seg->deliver(cfg, reinterpret_cast<uint8_t*>(data2));
    seg->deliver(cfg, reinterpret_cast<uint8_t*>(data3));
    seg->poll();
    ASSERT_TRUE(node.seen().empty());

    node.set_consume(true);
    seg->poll(); // consumes block 1
    seg->poll(); // takes and consumes block 3
    seg->poll();
    ASSERT_EQ(node.seen().size(), 2U);
    ASSERT_EQ(node.seen()[0], 1U);
    ASSERT_EQ(node.seen()[1], 100U);
}

// A block delivered before a Configure carries the old config: it is dropped,
// not taken as a second reconfigure back to the old config.
TEST_CASE(chain_segment_configure_drops_stale_pending_block)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    auto& node = static_cast<mocks::MockNode&>(seg->entry_node());

    BufferConfig cfg1 = BufferConfig::deinterleaved<uint32_t>(4, 1);
    BufferConfig cfg2 = BufferConfig::deinterleaved<uint32_t>(4, 2);
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = cfg1});
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    const int stops_before = node.stop_count();

    uint32_t data1[] = {1, 2, 3, 4};
    seg->deliver(cfg1, reinterpret_cast<uint8_t*>(data1));
    seg->post({.kind = SegmentCommand::Kind::Configure, .config = cfg2});
    seg->poll();

    ASSERT_EQ(node.stop_count(), stops_before + 1);
    ASSERT_TRUE(node.get_input()->get_cfg() == cfg2);
    ASSERT_FALSE(node.get_input()->is_filled());
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);
}

// Two Configures in one poll: the block delivered for the second one is kept.
TEST_CASE(chain_segment_back_to_back_configures_keep_newest_block)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());
    auto& node = static_cast<mocks::MockNode&>(seg->entry_node());

    BufferConfig cfg1 = BufferConfig::deinterleaved<uint32_t>(4, 1);
    BufferConfig cfg2 = BufferConfig::deinterleaved<uint32_t>(4, 2);
    seg->post({.kind = SegmentCommand::Kind::Configure, .config = cfg1});
    seg->post({.kind = SegmentCommand::Kind::Configure, .config = cfg2});
    uint32_t data2[] = {1, 2, 3, 4, 5, 6, 7, 8};
    seg->deliver(cfg2, reinterpret_cast<uint8_t*>(data2));
    seg->poll();

    ASSERT_TRUE(node.get_input()->get_cfg() == cfg2);
    ASSERT_TRUE(node.get_input()->is_filled());
}

namespace {

atl::Function<void()>* s_on_configure = nullptr;

// Runs s_on_configure once from configure(), i.e. while a Configure is applied.
class HookNode : public mocks::MockNode
{
public:
    using MockNode::MockNode;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        const bool ok = MockNode::configure(atl::move(input), params);
        if (s_on_configure != nullptr) {
            auto* hook = atl::exchange(s_on_configure, nullptr);
            (*hook)();
        }
        return ok;
    }
};

} // namespace

// A Configure and its block arriving while an earlier Configure is applied: the
// block is kept for the next poll, not dropped as stale.
TEST_CASE(chain_segment_block_for_next_configure_survives_drain)
{
    NodeFactory factory;
    factory.add<HookNode>(200, "HookNode");
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    auto seg =
        ChainSegment::create(create_definition_with_upstream(upstream_seg), factory, "", link);
    ASSERT_NOT_NULL(seg.get());

    BufferConfig cfg1 = BufferConfig::deinterleaved<uint32_t>(4, 1);
    BufferConfig cfg2 = BufferConfig::deinterleaved<uint32_t>(4, 2);
    uint32_t data2[] = {1, 2, 3, 4, 5, 6, 7, 8};
    atl::Function<void()> upstream = [&] {
        seg->post({.kind = SegmentCommand::Kind::Configure, .config = cfg2});
        seg->deliver(cfg2, reinterpret_cast<uint8_t*>(data2));
    };
    s_on_configure = &upstream;

    seg->post({.kind = SegmentCommand::Kind::Configure, .config = cfg1});
    seg->poll();
    seg->poll();

    auto& node = static_cast<mocks::MockNode&>(seg->entry_node());
    ASSERT_TRUE(node.get_input()->get_cfg() == cfg2);
    ASSERT_TRUE(node.get_input()->is_filled());
}

// =============================================================================
// Reconfigure During RUNNING Tests
// =============================================================================

TEST_CASE(chain_segment_reconfigure_during_running)
{
    auto link = atl::make_rc<mocks::MockMessageLink>(1);
    ChainSegmentId upstream_seg{.host = 0, .chain = 1, .occurrence = 0};
    ChainSegmentDefinition def = create_definition_with_upstream(upstream_seg);

    auto seg = ChainSegment::create(def, make_test_factory(), "", link);
    ASSERT_NOT_NULL(seg.get());

    // Configure and drive to RUNNING
    BufferConfig cfg1 = BufferConfig::deinterleaved<uint32_t>(4, 1);
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = cfg1});
    apply_command(*seg, SegmentCommand::Kind::Start);
    apply_command(*seg, SegmentCommand::Kind::Resume);
    uint32_t data1[] = {1, 2, 3, 4};
    seg->deliver(cfg1, reinterpret_cast<uint8_t*>(data1));
    seg->poll();
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);

    // Send config-only message with different size to trigger reconfigure
    BufferConfig cfg2 = BufferConfig::deinterleaved<uint32_t>(8, 2);
    apply_command(*seg, {.kind = SegmentCommand::Kind::Configure, .config = cfg2});

    // Should return to RUNNING after reconfigure
    ASSERT_EQ(seg->state(), SegmentState::RUNNING);
}
