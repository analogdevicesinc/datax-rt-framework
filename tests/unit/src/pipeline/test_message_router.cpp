/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <string.h>

#include "core/link_messages.hpp"
#include "core/message_router.hpp"
#include "core/pipeline.hpp"
#include "framework/test_entry.hpp"
#include "mock_message_link.hpp"
#include "modules/stream_link.hpp"
#include "modules/stream_port.hpp"

using namespace ADI::dxrt;

// Helper: mock host/pipeline listeners for verifying proxy delivery
struct MockHostHandler : public HostMessageHandler
{
    mutable atl::Vector<ControlMessage> control_messages;
    mutable atl::Vector<DataMessage> data_messages;
    mutable atl::Vector<SetParamMessage> set_param_messages;
    mutable atl::Vector<TapMessage> tap_messages;

    void on_control_message(const ControlMessage& msg) const override
    {
        control_messages.push_back(msg);
    }

    void on_data_message(const DataMessage& msg) const override { data_messages.push_back(msg); }

    void on_set_param_message(const SetParamMessage& msg) const override
    {
        set_param_messages.push_back(msg);
    }

    void on_tap_message(const TapMessage& msg) const override { tap_messages.push_back(msg); }
};

struct MockPipelineHandler : public PipelineMessageHandler
{
    mutable atl::Vector<NodeInfoMessage> node_info_messages;

    void on_node_info(const NodeInfoMessage& msg) const override
    {
        node_info_messages.push_back(msg);
    }
};

// =============================================================================
// MessageRouter Unit Tests
// =============================================================================

TEST_CASE(composite_data_message_routes_to_correct_child_link)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    DataMessage msg_a{};
    msg_a.dest_host = HOST_A;
    msg_a.source_host = LOCAL;

    DataMessage msg_b{};
    msg_b.dest_host = HOST_B;
    msg_b.source_host = LOCAL;

    ASSERT_TRUE(composite.send(msg_a));
    ASSERT_TRUE(composite.send(msg_b));

    ASSERT_EQ(mock_a->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_a->get_sent_data_messages()[0].dest_host, HOST_A);
    ASSERT_EQ(mock_b->get_sent_data_messages()[0].dest_host, HOST_B);
}

TEST_CASE(composite_unroutable_host_returns_false)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;
    constexpr HostId UNKNOWN = 99;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    DataMessage msg{};
    msg.dest_host = UNKNOWN;
    msg.source_host = LOCAL;

    ASSERT_FALSE(composite.send(msg));
    ASSERT_EQ(mock_a->get_sent_data_messages().size(), size_t{0});
}

TEST_CASE(composite_broadcast_control_delivers_local_and_all_remotes)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    broadcast.chain_id = atl::Some(ChainId{1});

    ASSERT_TRUE(composite.send(broadcast));

    // Local host listener receives it
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::LOAD);

    // Each child link receives a unicast copy
    ASSERT_EQ(mock_a->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_control_messages().size(), size_t{1});

    // The copies are unicast (dest_host is set)
    ASSERT_TRUE(mock_a->get_sent_control_messages()[0].dest_host.is_some());
    ASSERT_EQ(mock_a->get_sent_control_messages()[0].dest_host.get_unsafe(), HOST_A);
    ASSERT_TRUE(mock_b->get_sent_control_messages()[0].dest_host.is_some());
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].dest_host.get_unsafe(), HOST_B);
}

TEST_CASE(composite_unicast_control_routes_correctly)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    ControlMessage unicast{};
    unicast.command = ControlCommand::START;
    unicast.dest_host = atl::Some(HOST_B);

    ASSERT_TRUE(composite.send(unicast));

    ASSERT_EQ(mock_a->get_sent_control_messages().size(), size_t{0});
    ASSERT_EQ(mock_b->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].command, ControlCommand::START);
}

TEST_CASE(composite_node_info_delivers_to_local_pm_listener)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockPipelineHandler pipeline_handler;
    composite.set_listener(nullptr, &pipeline_handler);

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 1;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(pipeline_handler.node_info_messages.size(), size_t{1});
    ASSERT_EQ(pipeline_handler.node_info_messages[0].source_host, HOST_A);
}

TEST_CASE(composite_poll_calls_all_child_links)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Inject a pending message into each mock — poll() should deliver them
    DataMessage data_a{};
    data_a.source_host = HOST_A;
    data_a.dest_host = LOCAL;
    mock_a->inject_data_message(data_a);

    DataMessage data_b{};
    data_b.source_host = HOST_B;
    data_b.dest_host = LOCAL;
    mock_b->inject_data_message(data_b);

    composite.poll();

    // Both arrived at host listener via the proxy
    ASSERT_EQ(host_handler.data_messages.size(), size_t{2});
}

TEST_CASE(composite_listener_proxy_forwards_inbound_messages)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    MockPipelineHandler pipeline_handler;
    composite.set_listener(&host_handler, &pipeline_handler);

    // Inject messages into the mock's pending queue, then poll
    ControlMessage ctrl{};
    ctrl.command = ControlCommand::STOP;
    mock_a->inject_control_message(ctrl);

    NodeInfoMessage info{};
    info.source_host = HOST_A;
    info.chain_id = 2;
    mock_a->inject_node_info_message(info);

    SetParamMessage sp{};
    sp.dest_host = LOCAL;
    sp.chain_id = 1;
    sp.node_id = 10;
    mock_a->inject_set_param_message(sp);

    composite.poll();

    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::STOP);
    ASSERT_EQ(pipeline_handler.node_info_messages.size(), size_t{1});
    ASSERT_EQ(pipeline_handler.node_info_messages[0].chain_id, ChainId{2});
    ASSERT_EQ(host_handler.set_param_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.set_param_messages[0].node_id, NodeId{10});
}

TEST_CASE(composite_set_param_routes_by_dest_host)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    SetParamMessage msg{};
    msg.dest_host = HOST_B;
    msg.chain_id = 1;
    msg.node_id = 5;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_a->get_sent_set_param_messages().size(), size_t{0});
    ASSERT_EQ(mock_b->get_sent_set_param_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_set_param_messages()[0].node_id, NodeId{5});
}

TEST_CASE(composite_tap_message_routes_by_dest_host)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    TapMessage msg{};
    msg.dest_host = HOST_A;
    msg.tapped_segment = ChainSegmentId{.host = HOST_A, .chain = 1, .occurrence = 0};
    msg.tap = atl::None;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_a->get_sent_tap_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_tap_messages().size(), size_t{0});
}

TEST_CASE(composite_get_host_id_returns_local_id)
{
    constexpr HostId LOCAL = 7;
    constexpr HostId HOST_A = 1;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    ASSERT_EQ(composite.get_host_id(), LOCAL);
}

TEST_CASE(composite_connect_partitions_hosts_to_correct_child_links)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    HostId to_connect[] = {HOST_A, HOST_B};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 2)));
}

TEST_CASE(composite_connect_returns_false_for_unknown_host)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;
    constexpr HostId UNKNOWN = 99;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    HostId to_connect[] = {HOST_A, UNKNOWN};
    ASSERT_FALSE(composite.connect(atl::Span<const HostId>(to_connect, 2)));
}

TEST_CASE(composite_broadcast_with_multi_host_route_sends_per_host_unicast)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts;
    hosts.push_back(HOST_A);
    hosts.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(hosts)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;

    ASSERT_TRUE(composite.send(broadcast));

    // Local delivery
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});

    // Two unicast copies sent (one per host) to the same child link
    ASSERT_EQ(mock->get_sent_control_messages().size(), size_t{2});

    bool found_a = false;
    bool found_b = false;
    for (const auto& msg : mock->get_sent_control_messages()) {
        ASSERT_TRUE(msg.dest_host.is_some());
        if (msg.dest_host.get_unsafe() == HOST_A) {
            found_a = true;
        }
        if (msg.dest_host.get_unsafe() == HOST_B) {
            found_b = true;
        }
    }
    ASSERT_TRUE(found_a);
    ASSERT_TRUE(found_b);
}

// =============================================================================
// Relay Tests — inbound messages for remote hosts are forwarded
// =============================================================================

TEST_CASE(composite_relays_data_message_to_correct_child_link)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Inject a message from HOST_A destined for HOST_B
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    mock_a->inject_data_message(msg);

    composite.poll();

    // Should be relayed to mock_b, NOT delivered locally
    ASSERT_EQ(mock_b->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_data_messages()[0].dest_host, HOST_B);
    ASSERT_EQ(host_handler.data_messages.size(), size_t{0});
}

TEST_CASE(composite_relays_set_param_message)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    SetParamMessage msg{};
    msg.dest_host = HOST_B;
    msg.chain_id = 1;
    msg.node_id = 42;
    mock_a->inject_set_param_message(msg);

    composite.poll();

    ASSERT_EQ(mock_b->get_sent_set_param_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_set_param_messages()[0].node_id, NodeId{42});
    ASSERT_EQ(host_handler.set_param_messages.size(), size_t{0});
}

TEST_CASE(composite_relays_tap_message)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    TapMessage msg{};
    msg.dest_host = HOST_B;
    msg.tapped_segment = ChainSegmentId{.host = HOST_B, .chain = 1, .occurrence = 0};
    msg.tap = atl::None;
    mock_a->inject_tap_message(msg);

    composite.poll();

    ASSERT_EQ(mock_b->get_sent_tap_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_tap_messages()[0].dest_host, HOST_B);
    ASSERT_EQ(host_handler.tap_messages.size(), size_t{0});
}

TEST_CASE(composite_relays_unicast_control_message)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    ControlMessage msg{};
    msg.command = ControlCommand::START;
    msg.dest_host = atl::Some(HOST_B);
    mock_a->inject_control_message(msg);

    composite.poll();

    ASSERT_EQ(mock_b->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].command, ControlCommand::START);
    ASSERT_EQ(host_handler.control_messages.size(), size_t{0});
}

TEST_CASE(composite_delivers_locally_when_dest_is_local_host)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    MockPipelineHandler pipeline_handler;
    composite.set_listener(&host_handler, &pipeline_handler);

    // Data message destined for LOCAL → local delivery, not forwarded
    DataMessage data{};
    data.source_host = HOST_A;
    data.dest_host = LOCAL;
    mock_a->inject_data_message(data);

    // Unicast control destined for LOCAL → local delivery
    ControlMessage ctrl{};
    ctrl.command = ControlCommand::STOP;
    ctrl.dest_host = atl::Some(LOCAL);
    mock_a->inject_control_message(ctrl);

    composite.poll();

    ASSERT_EQ(host_handler.data_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.data_messages[0].source_host, HOST_A);
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::STOP);

    // Data messages are NOT re-broadcast (only control messages are)
    ASSERT_EQ(mock_b->get_sent_data_messages().size(), size_t{0});

    // Control unicast-to-self is re-broadcast to other direct peers
    // (mock_a is the source/polling link so it's skipped, mock_b gets it)
    ASSERT_EQ(mock_b->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].dest_host.get_unsafe(), HOST_B);
}

TEST_CASE(composite_relay_unroutable_host_drops_message)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;
    constexpr HostId UNKNOWN = 99;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Message for unknown host — should be dropped, not crash
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = UNKNOWN;
    mock_a->inject_data_message(msg);

    composite.poll();

    // Not delivered locally, not forwarded anywhere
    ASSERT_EQ(host_handler.data_messages.size(), size_t{0});
}

TEST_CASE(composite_relays_broadcast_control_from_leaf_to_other_leaves)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes_arr[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // HOST_A sends a broadcast (arrives via mock_a's poll)
    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    mock_a->inject_control_message(broadcast);

    composite.poll();

    // Local delivery
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::LOAD);

    // Relayed to mock_b (the other leaf) as unicast
    ASSERT_EQ(mock_b->get_sent_control_messages().size(), size_t{1});
    ASSERT_TRUE(mock_b->get_sent_control_messages()[0].dest_host.is_some());
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].dest_host.get_unsafe(), HOST_B);

    // NOT echoed back to mock_a (the sender)
    ASSERT_EQ(mock_a->get_sent_control_messages().size(), size_t{0});
}

// =============================================================================
// 3-Host Star Topology Tests (mirrors composite_demo scenario)
//
// Topology: Linux (parent) <--stream--> HUB <--intercore--> LEAF
// Linux sends broadcasts that HUB must relay to LEAF.
// =============================================================================

TEST_CASE(composite_3host_full_state_transition_sequence)
{
    // PipelineManager sends LOAD, START, RESUME in sequence as broadcasts.
    // All must reach LEAF through the hub.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Simulate the PipelineManager's set_state(RUNNING) sequence: LOAD, START, RESUME
    ControlMessage load{
        .command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };
    ControlMessage start{
        .command = ControlCommand::START, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };
    ControlMessage resume{
        .command = ControlCommand::RESUME, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };

    mock_stream->inject_control_message(load);
    mock_stream->inject_control_message(start);
    mock_stream->inject_control_message(resume);

    composite.poll();

    // HUB receives all 3 locally
    ASSERT_EQ(host_handler.control_messages.size(), size_t{3});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::LOAD);
    ASSERT_EQ(host_handler.control_messages[1].command, ControlCommand::START);
    ASSERT_EQ(host_handler.control_messages[2].command, ControlCommand::RESUME);

    // LEAF receives all 3 relayed
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{3});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].command, ControlCommand::LOAD);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[1].command, ControlCommand::START);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[2].command, ControlCommand::RESUME);

    // Each is unicast to LEAF
    for (size_t i = 0; i < 3; ++i) {
        ASSERT_TRUE(mock_intercore->get_sent_control_messages()[i].dest_host.is_some());
        ASSERT_EQ(mock_intercore->get_sent_control_messages()[i].dest_host.get_unsafe(), LEAF);
    }

    // None echoed back to Linux
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{0});
}

TEST_CASE(composite_3host_config_data_message_relay_to_leaf)
{
    // Config cascade: Linux S0 sends config DataMessage to HUB S0 (dest_host=HUB).
    // HUB processes it locally. Then HUB S0 sends config downstream to LEAF S0
    // (dest_host=LEAF). The composite routes it via intercore.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Step 1: Config arrives from Linux destined for HUB (local delivery)
    DataMessage config_to_hub{};
    config_to_hub.source_host = LINUX;
    config_to_hub.dest_host = HUB;
    config_to_hub.dest_segment = ChainSegmentId{.host = HUB, .chain = 0, .occurrence = 0};
    config_to_hub.buffer_config =
        BufferConfig{.elements_per_channel = 256, .element_size = 4, .channels_count = 1};
    config_to_hub.data = nullptr; // config-only
    mock_stream->inject_data_message(config_to_hub);

    composite.poll();

    // HUB host listener receives the config locally
    ASSERT_EQ(host_handler.data_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.data_messages[0].dest_host, HUB);
    ASSERT_EQ(host_handler.data_messages[0].data, nullptr); // config-only

    // Nothing forwarded to intercore (it was for HUB)
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{0});

    // Step 2: HUB segment configures and sends config downstream to LEAF
    // (This happens via composite.send(DataMessage) from the segment)
    DataMessage config_to_leaf{};
    config_to_leaf.source_host = HUB;
    config_to_leaf.dest_host = LEAF;
    config_to_leaf.dest_segment = ChainSegmentId{.host = LEAF, .chain = 0, .occurrence = 0};
    config_to_leaf.buffer_config =
        BufferConfig{.elements_per_channel = 256, .element_size = 4, .channels_count = 1};
    config_to_leaf.data = nullptr;

    ASSERT_TRUE(composite.send(config_to_leaf));

    // intercore child link receives the config for LEAF
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].dest_host, LEAF);
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].data, nullptr);
}

TEST_CASE(composite_3host_data_relay_leaf_to_linux_through_hub)
{
    // LEAF S0 sends real data to Linux S1 (dest_host=LINUX).
    // Message arrives at HUB via intercore poll → composite relays to stream link.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // LEAF sends data destined for Linux (passes through hub)
    uint8_t fake_data[16] = {1, 2, 3, 4};
    DataMessage data_to_linux{};
    data_to_linux.source_host = LEAF;
    data_to_linux.dest_host = LINUX;
    data_to_linux.dest_segment = ChainSegmentId{.host = LINUX, .chain = 0, .occurrence = 1};
    data_to_linux.buffer_config =
        BufferConfig{.elements_per_channel = 4, .element_size = 4, .channels_count = 1};
    data_to_linux.data = fake_data;
    mock_intercore->inject_data_message(data_to_linux);

    composite.poll();

    // NOT delivered locally (dest_host != HUB)
    ASSERT_EQ(host_handler.data_messages.size(), size_t{0});

    // Relayed to stream link (Linux)
    ASSERT_EQ(mock_stream->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_stream->get_sent_data_messages()[0].dest_host, LINUX);
    ASSERT_EQ(mock_stream->get_sent_data_messages()[0].source_host, LEAF);
}

TEST_CASE(composite_3host_data_relay_linux_to_leaf_through_hub)
{
    // Linux sends data destined for LEAF (passes through hub)
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    uint8_t fake_data[8] = {5, 6, 7, 8};
    DataMessage data_to_leaf{};
    data_to_leaf.source_host = LINUX;
    data_to_leaf.dest_host = LEAF;
    data_to_leaf.dest_segment = ChainSegmentId{.host = LEAF, .chain = 0, .occurrence = 0};
    data_to_leaf.buffer_config =
        BufferConfig{.elements_per_channel = 2, .element_size = 4, .channels_count = 1};
    data_to_leaf.data = fake_data;
    mock_stream->inject_data_message(data_to_leaf);

    composite.poll();

    // NOT delivered locally
    ASSERT_EQ(host_handler.data_messages.size(), size_t{0});

    // Relayed to intercore link (LEAF)
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].dest_host, LEAF);
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].source_host, LINUX);
}

TEST_CASE(composite_3host_node_info_from_leaf_reaches_pm)
{
    // LEAF's HostRuntime sends NodeInfo after reaching IDLE.
    // It flows: LEAF HostRuntime → intercore link → HUB composite → pipeline listener.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockPipelineHandler pipeline_handler;
    composite.set_listener(nullptr, &pipeline_handler);

    NodeInfoMessage info{};
    info.source_host = LEAF;
    info.chain_id = 0;
    mock_intercore->inject_node_info_message(info);

    composite.poll();

    // Pipeline listener on HUB receives it
    ASSERT_EQ(pipeline_handler.node_info_messages.size(), size_t{1});
    ASSERT_EQ(pipeline_handler.node_info_messages[0].source_host, LEAF);
}

TEST_CASE(composite_3host_set_param_from_linux_to_leaf_relayed)
{
    // Linux sends SetParam to a node on LEAF. hub relays it.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    SetParamMessage sp{};
    sp.dest_host = LEAF;
    sp.chain_id = 0;
    sp.node_id = 3;
    sp.param.name = "scale_linear";
    sp.param.value = "5";
    mock_stream->inject_set_param_message(sp);

    composite.poll();

    // NOT delivered locally (dest is LEAF, not HUB)
    ASSERT_EQ(host_handler.set_param_messages.size(), size_t{0});

    // Relayed to intercore
    ASSERT_EQ(mock_intercore->get_sent_set_param_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_set_param_messages()[0].dest_host, LEAF);
    ASSERT_EQ(mock_intercore->get_sent_set_param_messages()[0].node_id, NodeId{3});
}

TEST_CASE(composite_3host_tap_from_linux_to_leaf_relayed)
{
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    TapMessage tap{};
    tap.dest_host = LEAF;
    tap.tapped_segment = ChainSegmentId{.host = LEAF, .chain = 0, .occurrence = 0};
    tap.tap = atl::None;
    mock_stream->inject_tap_message(tap);

    composite.poll();

    ASSERT_EQ(host_handler.tap_messages.size(), size_t{0});
    ASSERT_EQ(mock_intercore->get_sent_tap_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_tap_messages()[0].dest_host, LEAF);
}

// =============================================================================
// Edge Cases: No listener, null safety, ordering
// =============================================================================

TEST_CASE(composite_no_listener_broadcast_does_not_crash)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 1));
    // Deliberately NOT setting a listener

    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;

    // Should not crash; child link still receives its copy
    ASSERT_TRUE(composite.send(broadcast));
    ASSERT_EQ(mock_a->get_sent_control_messages().size(), size_t{1});
}

TEST_CASE(composite_no_listener_inbound_messages_do_not_crash)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 1));
    // No listener set

    // Inject messages of various types destined for LOCAL
    DataMessage data{};
    data.source_host = HOST_A;
    data.dest_host = LOCAL;
    mock_a->inject_data_message(data);

    ControlMessage ctrl{};
    ctrl.command = ControlCommand::STOP;
    ctrl.dest_host = atl::Some(LOCAL);
    mock_a->inject_control_message(ctrl);

    SetParamMessage sp{};
    sp.dest_host = LOCAL;
    mock_a->inject_set_param_message(sp);

    TapMessage tap{};
    tap.dest_host = LOCAL;
    mock_a->inject_tap_message(tap);

    // Should not crash
    composite.poll();
}

TEST_CASE(composite_broadcast_relay_preserves_chain_id)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);
    atl::Vector<HostId> hosts_b;
    hosts_b.push_back(HOST_B);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
        {.link = mock_b, .peers = atl::move(hosts_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Broadcast with specific chain_id
    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    broadcast.chain_id = atl::Some(ChainId{7});
    mock_a->inject_control_message(broadcast);

    composite.poll();

    // chain_id preserved in local delivery
    ASSERT_TRUE(host_handler.control_messages[0].chain_id.is_some());
    ASSERT_EQ(host_handler.control_messages[0].chain_id.get_unsafe(), ChainId{7});

    // chain_id preserved in relay
    ASSERT_TRUE(mock_b->get_sent_control_messages()[0].chain_id.is_some());
    ASSERT_EQ(mock_b->get_sent_control_messages()[0].chain_id.get_unsafe(), ChainId{7});
}

TEST_CASE(composite_outbound_broadcast_also_delivers_locally)
{
    // When HUB's own HostRuntime calls composite.send(broadcast), it must
    // deliver locally AND to all child links.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    ControlMessage broadcast{};
    broadcast.command = ControlCommand::UNLOAD;
    broadcast.dest_host = atl::None;
    broadcast.chain_id = atl::None;

    ASSERT_TRUE(composite.send(broadcast));

    // Local
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::UNLOAD);

    // Both child links get unicast copies
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].dest_host.get_unsafe(), LEAF);
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_stream->get_sent_control_messages()[0].dest_host.get_unsafe(), LINUX);
}

TEST_CASE(composite_inbound_unicast_to_self_relayed_to_other_peers)
{
    // A unicast control message destined for the hub itself is delivered
    // locally AND re-broadcast to other direct peers (not the source).
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Linux sends unicast to HUB specifically
    ControlMessage unicast_to_hub{};
    unicast_to_hub.command = ControlCommand::STOP;
    unicast_to_hub.dest_host = atl::Some(HUB);
    mock_stream->inject_control_message(unicast_to_hub);

    composite.poll();

    // Delivered locally
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::STOP);

    // Re-broadcast to LEAF (other direct peer, not source link)
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].dest_host.get_unsafe(), LEAF);
    // NOT echoed back to Linux (source link skipped)
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{0});
}

TEST_CASE(composite_send_data_to_unroutable_host_returns_false)
{
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 1));

    DataMessage msg{};
    msg.source_host = HUB;
    msg.dest_host = 99; // unknown host
    msg.dest_segment = ChainSegmentId{.host = 99, .chain = 0, .occurrence = 0};

    ASSERT_FALSE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{0});
}

TEST_CASE(composite_send_control_to_unroutable_host_returns_false)
{
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 1));

    ControlMessage msg{};
    msg.command = ControlCommand::START;
    msg.dest_host = atl::Some(HostId{99});

    ASSERT_FALSE(composite.send(msg));
}

TEST_CASE(composite_multiple_hosts_on_same_link_relay_both)
{
    // Two hosts reachable over the same intercore-like link
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE_A = 1;
    constexpr HostId REMOTE_B = 2;
    constexpr HostId STREAM_HOST = 3;

    auto mock_shared = atl::make_rc<mocks::MockMessageLink>(REMOTE_A);
    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(STREAM_HOST);
    mock_shared->set_deliver_broadcasts_to_listener(false);
    mock_stream->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> shared_hosts;
    shared_hosts.push_back(REMOTE_A);
    shared_hosts.push_back(REMOTE_B);
    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(STREAM_HOST);

    LinkRoute routes[] = {
        {.link = mock_shared, .peers = atl::move(shared_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 2));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Broadcast from stream host
    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    mock_stream->inject_control_message(broadcast);

    composite.poll();

    // Local delivery
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});

    // Shared link gets TWO unicast copies (one per host it serves)
    ASSERT_EQ(mock_shared->get_sent_control_messages().size(), size_t{2});
    bool found_a = false;
    bool found_b = false;
    for (const auto& msg : mock_shared->get_sent_control_messages()) {
        if (msg.dest_host.get_unsafe() == REMOTE_A) {
            found_a = true;
        }
        if (msg.dest_host.get_unsafe() == REMOTE_B) {
            found_b = true;
        }
    }
    ASSERT_TRUE(found_a);
    ASSERT_TRUE(found_b);

    // Stream not echoed back
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{0});
}

// =============================================================================
// Listener Race Condition Tests
//
// These tests document the exact bug fixed in main_hub.cpp: when the composite
// receives a broadcast LOAD via poll() before a host listener is set, the message
// is lost locally (HUB never materializes segments) but still relayed to other
// child links (LEAF gets it). The fix is to always set the listener before
// connect (the safe run_host overload does this).
// =============================================================================

TEST_CASE(composite_broadcast_load_lost_when_no_host_listener_set)
{
    // Documents the bug: LOAD arrives via child link poll, m_host_listener is
    // nullptr. LOAD is NOT delivered locally, but IS relayed to other child links.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));
    // Deliberately NOT setting a listener — simulates the race window

    // Linux sends broadcast LOAD (arrives via stream child link poll)
    ControlMessage load{};
    load.command = ControlCommand::LOAD;
    load.dest_host = atl::None;
    load.chain_id = atl::Some(ChainId{0});
    mock_stream->inject_control_message(load);

    composite.poll();

    // Relay to LEAF still fires (LEAF gets LOAD)
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].command, ControlCommand::LOAD);

    // Local delivery is SKIPPED — no host listener, message lost
    // (This is the bug scenario: HUB never materializes its segments)
}

TEST_CASE(composite_safe_listener_before_connect_full_sequence)
{
    // Simulates the correct main_hub.cpp flow after the fix:
    // 1. Create composite
    // 2. Set listener (run_host does this internally before connect)
    // 3. LOAD arrives via child link
    // 4. Assert: host listener received LOAD AND intercore link received relay
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    // Step 1: Create composite
    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    // Step 2: Set listener (simulates what run_host does before connect)
    MockHostHandler host_handler;
    MockPipelineHandler pipeline_handler;
    composite.set_listener(&host_handler, &pipeline_handler);

    // Step 3: Simulate LOAD + START + RESUME arriving during/after connect
    ControlMessage load{
        .command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };
    ControlMessage start{
        .command = ControlCommand::START, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };
    ControlMessage resume{
        .command = ControlCommand::RESUME, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})
    };
    mock_stream->inject_control_message(load);
    mock_stream->inject_control_message(start);
    mock_stream->inject_control_message(resume);

    composite.poll();

    // Step 4: All messages delivered locally
    ASSERT_EQ(host_handler.control_messages.size(), size_t{3});
    ASSERT_EQ(host_handler.control_messages[0].command, ControlCommand::LOAD);
    ASSERT_EQ(host_handler.control_messages[1].command, ControlCommand::START);
    ASSERT_EQ(host_handler.control_messages[2].command, ControlCommand::RESUME);

    // Step 5: All messages relayed to LEAF
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{3});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].command, ControlCommand::LOAD);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[1].command, ControlCommand::START);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[2].command, ControlCommand::RESUME);

    // Each relay is unicast to LEAF
    for (size_t i = 0; i < 3; ++i) {
        ASSERT_TRUE(mock_intercore->get_sent_control_messages()[i].dest_host.is_some());
        ASSERT_EQ(mock_intercore->get_sent_control_messages()[i].dest_host.get_unsafe(), LEAF);
    }
}

// =============================================================================
// Existing Edge Case Tests
// =============================================================================

TEST_CASE(composite_set_listener_replaces_previous)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 1));

    MockHostHandler host1;
    MockHostHandler host2;
    composite.set_listener(&host1, nullptr);

    ControlMessage msg{};
    msg.command = ControlCommand::LOAD;
    msg.dest_host = atl::None;
    composite.send(msg);

    ASSERT_EQ(host1.control_messages.size(), size_t{1});
    ASSERT_EQ(host2.control_messages.size(), size_t{0});

    // Replace listener
    composite.set_listener(&host2, nullptr);

    composite.send(msg);

    // host1 doesn't get new messages, host2 does
    ASSERT_EQ(host1.control_messages.size(), size_t{1});
    ASSERT_EQ(host2.control_messages.size(), size_t{1});
}

TEST_CASE(composite_constructor_sets_child_link_listeners)
{
    // Verify that the composite sets itself as the listener on each child link
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hosts_a;
    hosts_a.push_back(HOST_A);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(hosts_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 1));

    // The mock should have the composite as its listener (set in constructor)
    ASSERT_NOT_NULL(mock_a->get_host_listener());
    ASSERT_NOT_NULL(mock_a->get_pipeline_listener());
}

// =============================================================================
// Integration Tests: Real StreamLink + MessageRouter
//
// These tests wire a real StreamLink (Linux side) to a
// MessageRouter (HUB side) through FakeStreamPorts, with a
// MockMessageLink standing in for the intercore path to LEAF. This catches bugs
// where the stream serialization/deserialization interacts badly with the
// composite's relay logic (e.g., broadcast flag not preserved on wire).
// =============================================================================

namespace {

class FakeStreamPort final : public StreamPort
{
public:
    FakeStreamPort() = default;

    void set_peer(FakeStreamPort* peer) { m_peer = peer; }

    bool write(atl::Span<const uint8_t> bytes) override
    {
        if (m_peer) {
            for (auto byte : bytes) {
                m_peer->m_rx_fifo.push_back(byte);
            }
        }
        return true;
    }

    size_t read_some(atl::Span<uint8_t> dst) override
    {
        size_t available = m_rx_fifo.size();
        size_t to_read = (available < dst.size()) ? available : dst.size();
        for (size_t i = 0; i < to_read; i++) {
            dst[i] = m_rx_fifo[0];
            m_rx_fifo.erase(static_cast<size_t>(0));
        }
        return to_read;
    }

    [[nodiscard]] bool is_connected() const override { return true; }

private:
    atl::Vector<uint8_t> m_rx_fifo;
    FakeStreamPort* m_peer = nullptr;
};

} // namespace

TEST_CASE(integration_stream_to_composite_full_state_sequence_relays)
{
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    auto hub_stream =
        atl::make_rc<StreamLink>(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);
    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = hub_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream->connect(hub_peers);

    MockHostHandler linux_host;
    linux_stream.set_listener(&linux_host, nullptr);
    MockHostHandler hub_host;
    composite.set_listener(&hub_host, nullptr);

    // Send LOAD, START, RESUME in rapid succession (mirrors PipelineManager::set_state)
    linux_stream.send(
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})}
    );
    linux_stream.send(
        {.command = ControlCommand::START,
         .dest_host = atl::None,
         .chain_id = atl::Some(ChainId{0})}
    );
    linux_stream.send(
        {.command = ControlCommand::RESUME,
         .dest_host = atl::None,
         .chain_id = atl::Some(ChainId{0})}
    );

    // Single poll picks up all frames
    composite.poll();

    // HUB got all 3
    ASSERT_EQ(hub_host.control_messages.size(), size_t{3});
    ASSERT_EQ(hub_host.control_messages[0].command, ControlCommand::LOAD);
    ASSERT_EQ(hub_host.control_messages[1].command, ControlCommand::START);
    ASSERT_EQ(hub_host.control_messages[2].command, ControlCommand::RESUME);

    // LEAF got all 3 relayed
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{3});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].command, ControlCommand::LOAD);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[1].command, ControlCommand::START);
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[2].command, ControlCommand::RESUME);
}

TEST_CASE(integration_stream_to_composite_config_data_delivered_locally)
{
    // Linux sends config-only DataMessage to HUB segment → delivered locally, not relayed
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    auto hub_stream =
        atl::make_rc<StreamLink>(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);
    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = hub_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream->connect(hub_peers);

    MockHostHandler linux_host;
    linux_stream.set_listener(&linux_host, nullptr);
    MockHostHandler hub_host;
    composite.set_listener(&hub_host, nullptr);

    // Linux sends config-only DataMessage to HUB S0
    DataMessage config{};
    config.source_host = LINUX;
    config.dest_host = HUB;
    config.dest_segment = ChainSegmentId{.host = HUB, .chain = 0, .occurrence = 0};
    config.buffer_config =
        BufferConfig{.elements_per_channel = 256, .element_size = 4, .channels_count = 1};
    config.data = nullptr;

    linux_stream.send(config);
    composite.poll();

    // Delivered to HUB host listener
    ASSERT_EQ(hub_host.data_messages.size(), size_t{1});
    ASSERT_EQ(hub_host.data_messages[0].dest_host, HUB);
    ASSERT_EQ(hub_host.data_messages[0].data, nullptr);
    ASSERT_EQ(hub_host.data_messages[0].buffer_config.elements_per_channel, uint32_t{256});

    // NOT relayed to intercore (it's for HUB, not LEAF)
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{0});
}

TEST_CASE(integration_stream_link_forwards_data_for_non_peer_host)
{
    // StreamLink forwards messages to its peer regardless of
    // dest_host. In a composite topology the peer's composite handles relay.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    StreamLink hub_stream(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream.connect(hub_peers);

    MockHostHandler hub_host;
    hub_stream.set_listener(&hub_host, nullptr);

    DataMessage data_to_leaf{};
    data_to_leaf.source_host = LINUX;
    data_to_leaf.dest_host = LEAF;
    data_to_leaf.dest_segment = ChainSegmentId{.host = LEAF, .chain = 0, .occurrence = 0};
    data_to_leaf.buffer_config =
        BufferConfig{.elements_per_channel = 128, .element_size = 4, .channels_count = 2};
    data_to_leaf.data = nullptr;

    ASSERT_TRUE(linux_stream.send(data_to_leaf));

    hub_stream.poll();

    // HUB receives the message — its composite would then relay to LEAF
    ASSERT_EQ(hub_host.data_messages.size(), size_t{1});
    ASSERT_EQ(hub_host.data_messages[0].dest_host, LEAF);
}

TEST_CASE(integration_composite_send_data_to_linux_via_stream)
{
    // HUB composite sends DataMessage to Linux → goes via stream link
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    auto hub_stream =
        atl::make_rc<StreamLink>(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);
    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = hub_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream->connect(hub_peers);

    MockHostHandler linux_host;
    linux_stream.set_listener(&linux_host, nullptr);
    MockHostHandler hub_host;
    composite.set_listener(&hub_host, nullptr);

    // HUB sends config downstream to Linux (simulating LEAF→Linux relay through HUB)
    DataMessage config_to_linux{};
    config_to_linux.source_host = LEAF;
    config_to_linux.dest_host = LINUX;
    config_to_linux.dest_segment = ChainSegmentId{.host = LINUX, .chain = 0, .occurrence = 1};
    config_to_linux.buffer_config =
        BufferConfig{.elements_per_channel = 256, .element_size = 4, .channels_count = 1};
    config_to_linux.data = nullptr;

    ASSERT_TRUE(composite.send(config_to_linux));

    // Linux receives it
    linux_stream.poll();

    ASSERT_EQ(linux_host.data_messages.size(), size_t{1});
    ASSERT_EQ(linux_host.data_messages[0].dest_host, LINUX);
    ASSERT_EQ(linux_host.data_messages[0].source_host, LEAF);
    ASSERT_EQ(linux_host.data_messages[0].data, nullptr);
}

TEST_CASE(integration_stream_broadcast_preserves_none_dest_on_wire)
{
    // Verifies the key property: a broadcast (dest_host=atl::None) sent via
    // StreamLink is received as dest_host=atl::None on the other end.
    // This is critical for the composite's relay logic.
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    StreamLink hub_stream(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream.connect(hub_peers);

    MockHostHandler hub_host;
    hub_stream.set_listener(&hub_host, nullptr);

    // Linux sends a broadcast
    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    broadcast.chain_id = atl::Some(ChainId{0});

    linux_stream.send(broadcast);
    hub_stream.poll();

    // HUB receives it with dest_host still atl::None (broadcast)
    ASSERT_EQ(hub_host.control_messages.size(), size_t{1});
    ASSERT_TRUE(hub_host.control_messages[0].dest_host.is_none());
    ASSERT_EQ(hub_host.control_messages[0].command, ControlCommand::LOAD);
    ASSERT_TRUE(hub_host.control_messages[0].chain_id.is_some());
    ASSERT_EQ(hub_host.control_messages[0].chain_id.get_unsafe(), ChainId{0});
}

TEST_CASE(integration_full_pipeline_load_config_cascade_3host)
{
    // End-to-end test of the exact composite_demo scenario:
    // Linux sends LOAD → HUB receives, relays to LEAF
    // Linux S0 sends config to HUB S0 → HUB delivers locally
    // HUB S0 sends config to LEAF S0 → composite routes to intercore
    // LEAF S0 sends config to Linux S1 → intercore→composite→stream→Linux
    //
    // This verifies the full config cascade path works.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    auto hub_stream =
        atl::make_rc<StreamLink>(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);
    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = hub_stream, .peers = atl::move(stream_hosts)},
    };

    MessageRouter composite(HUB, atl::Span<const LinkRoute>(routes, 2));

    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);
    HostId hub_peers[] = {LINUX};
    hub_stream->connect(hub_peers);

    MockHostHandler linux_host;
    linux_stream.set_listener(&linux_host, nullptr);
    MockHostHandler hub_host;
    composite.set_listener(&hub_host, nullptr);

    BufferConfig buf_cfg{.elements_per_channel = 256, .element_size = 4, .channels_count = 1};

    // Step 1: Linux sends LOAD broadcast
    linux_stream.send(
        {.command = ControlCommand::LOAD, .dest_host = atl::None, .chain_id = atl::Some(ChainId{0})}
    );
    composite.poll();

    ASSERT_EQ(hub_host.control_messages.size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});

    // Step 2: Linux S0 (head) sends config to HUB S0
    DataMessage config_linux_to_hub{};
    config_linux_to_hub.source_host = LINUX;
    config_linux_to_hub.dest_host = HUB;
    config_linux_to_hub.dest_segment = ChainSegmentId{.host = HUB, .chain = 0, .occurrence = 0};
    config_linux_to_hub.buffer_config = buf_cfg;
    config_linux_to_hub.data = nullptr;

    linux_stream.send(config_linux_to_hub);
    composite.poll();

    // HUB got the config locally
    ASSERT_EQ(hub_host.data_messages.size(), size_t{1});
    ASSERT_EQ(hub_host.data_messages[0].dest_host, HUB);

    // Step 3: HUB S0 sends config downstream to LEAF S0 (via composite.send)
    DataMessage config_hub_to_leaf{};
    config_hub_to_leaf.source_host = HUB;
    config_hub_to_leaf.dest_host = LEAF;
    config_hub_to_leaf.dest_segment = ChainSegmentId{.host = LEAF, .chain = 0, .occurrence = 0};
    config_hub_to_leaf.buffer_config = buf_cfg;
    config_hub_to_leaf.data = nullptr;

    ASSERT_TRUE(composite.send(config_hub_to_leaf));

    // LEAF receives config via intercore
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].dest_host, LEAF);
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].data, nullptr);

    // Step 4: LEAF S0 sends config downstream to Linux S1
    // (arrives at composite via intercore poll, relays to stream)
    DataMessage config_leaf_to_linux{};
    config_leaf_to_linux.source_host = LEAF;
    config_leaf_to_linux.dest_host = LINUX;
    config_leaf_to_linux.dest_segment = ChainSegmentId{.host = LINUX, .chain = 0, .occurrence = 1};
    config_leaf_to_linux.buffer_config = buf_cfg;
    config_leaf_to_linux.data = nullptr;
    mock_intercore->inject_data_message(config_leaf_to_linux);

    composite.poll();

    // Linux polls to receive it
    linux_stream.poll();

    // Linux host listener receives config for S1
    ASSERT_EQ(linux_host.data_messages.size(), size_t{1});
    ASSERT_EQ(linux_host.data_messages[0].dest_host, LINUX);
    ASSERT_EQ(linux_host.data_messages[0].source_host, LEAF);
    ASSERT_EQ(linux_host.data_messages[0].dest_segment.host, LINUX);
    ASSERT_EQ(linux_host.data_messages[0].dest_segment.occurrence, uint16_t{1});
    ASSERT_EQ(linux_host.data_messages[0].data, nullptr);
    ASSERT_EQ(linux_host.data_messages[0].buffer_config.elements_per_channel, uint32_t{256});
}

TEST_CASE(integration_stream_coalesced_batch_handshake_and_load)
{
    // Simulates: HelloAck + LOAD frame arrive in the same read batch during
    // connect(). If listener is set before connect, the LOAD is delivered.
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto* linux_port_raw = new FakeStreamPort();
    auto* hub_port_raw = new FakeStreamPort();
    linux_port_raw->set_peer(hub_port_raw);
    hub_port_raw->set_peer(linux_port_raw);

    StreamLink linux_stream(LINUX, atl::UniquePtr<StreamPort>(linux_port_raw), LINUX);
    auto hub_stream =
        atl::make_rc<StreamLink>(HUB, atl::UniquePtr<StreamPort>(hub_port_raw), LINUX);

    // Set up HUB host listener BEFORE connect (safe ordering)
    MockHostHandler hub_host;
    hub_stream->set_listener(&hub_host, nullptr);

    // Connect Linux side first (sends Hello to HUB port's RX buffer)
    HostId linux_peers[] = {HUB};
    linux_stream.connect(linux_peers);

    // Now Linux immediately sends a broadcast LOAD (before HUB even connects).
    // This means Hello + LOAD bytes are sitting in the HUB port's RX buffer.
    ControlMessage load{};
    load.command = ControlCommand::LOAD;
    load.dest_host = atl::None;
    load.chain_id = atl::Some(ChainId{0});
    linux_stream.send(load);

    // HUB connects — handshake reads HelloAck AND the LOAD in the same batch
    HostId hub_peers[] = {LINUX};
    hub_stream->connect(hub_peers);

    // Poll to process any remaining frames
    hub_stream->poll();

    // HUB host listener received the LOAD that was coalesced with the handshake
    ASSERT_GE(hub_host.control_messages.size(), size_t{1});
    bool found_load = false;
    for (const auto& msg : hub_host.control_messages) {
        if (msg.command == ControlCommand::LOAD) {
            found_load = true;
            ASSERT_TRUE(msg.chain_id.is_some());
            ASSERT_EQ(msg.chain_id.get_unsafe(), ChainId{0});
        }
    }
    ASSERT_TRUE(found_load);
}

// =============================================================================
// BFS Topology Routing Tests
// =============================================================================

TEST_CASE(composite_bfs_routes_indirect_host_through_direct_peer)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    DataMessage msg_hub{};
    msg_hub.dest_host = HUB;
    msg_hub.source_host = LEAF;
    ASSERT_TRUE(composite.send(msg_hub));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});

    DataMessage msg_linux{};
    msg_linux.dest_host = LINUX;
    msg_linux.source_host = LEAF;
    ASSERT_TRUE(composite.send(msg_linux));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{2});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[1].dest_host, LINUX);
}

TEST_CASE(composite_bfs_direct_routes_not_overwritten)
{
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        HUB, atl::Span<const LinkRoute>(routes, 2), atl::Span<const TopologyEdge>(topology, 2)
    );

    DataMessage msg_linux{};
    msg_linux.dest_host = LINUX;
    msg_linux.source_host = HUB;
    ASSERT_TRUE(composite.send(msg_linux));
    ASSERT_EQ(mock_stream->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{0});

    DataMessage msg_leaf{};
    msg_leaf.dest_host = LEAF;
    msg_leaf.source_host = HUB;
    ASSERT_TRUE(composite.send(msg_leaf));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_stream->get_sent_data_messages().size(), size_t{1});
}

TEST_CASE(composite_bfs_control_message_indirect_route)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    ControlMessage msg{};
    msg.command = ControlCommand::START;
    msg.dest_host = atl::Some(LINUX);

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});
}

TEST_CASE(composite_bfs_set_param_indirect_route)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    SetParamMessage msg{};
    msg.dest_host = LINUX;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_set_param_messages().size(), size_t{1});
}

TEST_CASE(composite_bfs_broadcast_only_to_direct_peers)
{
    // Linux has one direct peer (HUB). BFS discovers LEAF via HUB.
    // A broadcast should only send one unicast to HUB, not two
    // (one to HUB + one to LEAF). HUB handles relaying to LEAF.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_stream->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_stream, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LINUX, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    ControlMessage broadcast{};
    broadcast.command = ControlCommand::LOAD;
    broadcast.dest_host = atl::None;
    broadcast.chain_id = atl::Some(ChainId{0});
    composite.send(broadcast);

    // Delivered locally
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});

    // Only one unicast to HUB (direct peer), not two to HUB+LEAF
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{1});
    ASSERT_TRUE(mock_stream->get_sent_control_messages()[0].dest_host.is_some());
    ASSERT_EQ(mock_stream->get_sent_control_messages()[0].dest_host.get_unsafe(), HUB);
}

TEST_CASE(composite_bfs_unicast_to_self_relays_to_other_direct_peers)
{
    // HUB has two direct peers (Linux, LEAF). When Linux sends a unicast
    // LOAD addressed to HUB, HUB should deliver locally AND relay to LEAF.
    // This is how broadcasts propagate through multi-hop topologies:
    // sender converts broadcast to unicast-per-direct-peer, receiver
    // re-broadcasts to its own direct peers.
    constexpr HostId HUB = 0;
    constexpr HostId LEAF = 1;
    constexpr HostId LINUX = 3;

    auto mock_stream = atl::make_rc<mocks::MockMessageLink>(LINUX);
    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_stream->set_deliver_broadcasts_to_listener(false);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> stream_hosts;
    stream_hosts.push_back(LINUX);
    atl::Vector<HostId> intercore_hosts;
    intercore_hosts.push_back(LEAF);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(intercore_hosts)},
        {.link = mock_stream, .peers = atl::move(stream_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        HUB, atl::Span<const LinkRoute>(routes, 2), atl::Span<const TopologyEdge>(topology, 2)
    );

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    // Linux sends LOAD as unicast to HUB (as composite does for broadcasts)
    ControlMessage load{};
    load.command = ControlCommand::LOAD;
    load.dest_host = atl::Some(HUB);
    load.chain_id = atl::Some(ChainId{0});

    mock_stream->inject_control_message(load);
    composite.poll();

    // Delivered locally
    ASSERT_EQ(host_handler.control_messages.size(), size_t{1});

    // Re-broadcast to LEAF (intercore), not back to Linux (stream is source)
    ASSERT_EQ(mock_intercore->get_sent_control_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_control_messages()[0].dest_host.get_unsafe(), LEAF);
    ASSERT_EQ(mock_stream->get_sent_control_messages().size(), size_t{0});
}

TEST_CASE(composite_bfs_tap_message_indirect_route)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    TapMessage msg{};
    msg.dest_host = LINUX;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_tap_messages().size(), size_t{1});
}

TEST_CASE(composite_bfs_data_message_preserves_dest_host)
{
    // When LEAF sends a DataMessage to Linux via the intercore link (indirect),
    // the message's dest_host must be preserved as Linux (not rewritten to HUB).
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> hub_hosts;
    hub_hosts.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock_intercore, .peers = atl::move(hub_hosts)},
    };

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    DataMessage msg{};
    msg.source_host = LEAF;
    msg.dest_host = LINUX;
    msg.data = nullptr;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].dest_host, LINUX);
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].source_host, LEAF);
}

// =============================================================================
// Derive-Mode and Connect Order Tests
// =============================================================================

TEST_CASE(composite_derive_mode_routes_to_topology_neighbor)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;
    constexpr HostId LINUX = 3;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    // Empty peers = derive from topology
    LinkRoute routes[] = {{.link = mock_intercore, .peers = {}}};

    TopologyEdge topology[] = {
        {LINUX, HUB},
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    // LEAF's topology neighbor is HUB; derive-mode should route to it
    DataMessage msg{};
    msg.dest_host = HUB;
    msg.source_host = LEAF;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_sent_data_messages()[0].dest_host, HUB);

    // BFS-discovered LINUX routes through HUB too
    DataMessage msg_linux{};
    msg_linux.dest_host = LINUX;
    msg_linux.source_host = LEAF;
    ASSERT_TRUE(composite.send(msg_linux));
    ASSERT_EQ(mock_intercore->get_sent_data_messages().size(), size_t{2});
}

TEST_CASE(composite_derive_mode_connect_passes_derived_peers)
{
    constexpr HostId LEAF = 1;
    constexpr HostId HUB = 0;

    auto mock_intercore = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock_intercore->set_deliver_broadcasts_to_listener(false);

    LinkRoute routes[] = {{.link = mock_intercore, .peers = {}}};

    TopologyEdge topology[] = {
        {HUB, LEAF},
    };

    MessageRouter composite(
        LEAF, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 1)
    );

    HostId to_connect[] = {HUB};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 1)));

    // Mock should have received HUB as the peer in connect()
    ASSERT_TRUE(mock_intercore->was_connected());
    ASSERT_EQ(mock_intercore->get_connect_peers().size(), size_t{1});
    ASSERT_EQ(mock_intercore->get_connect_peers()[0], HUB);
}

TEST_CASE(composite_connect_order_follows_route_declaration_order)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    int counter = 0;
    mock_a->set_connect_order_counter(&counter);
    mock_b->set_connect_order_counter(&counter);

    atl::Vector<HostId> peers_a;
    peers_a.push_back(HOST_A);
    atl::Vector<HostId> peers_b;
    peers_b.push_back(HOST_B);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(peers_a)},
        {.link = mock_b, .peers = atl::move(peers_b)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 2));

    HostId to_connect[] = {HOST_A, HOST_B};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 2)));

    // mock_a was listed first, so it connects first
    ASSERT_EQ(mock_a->get_connect_order(), 0);
    ASSERT_EQ(mock_b->get_connect_order(), 1);
}

TEST_CASE(composite_connect_order_reversed_when_routes_swapped)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId HOST_B = 2;
    constexpr HostId LOCAL = 0;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(HOST_B);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    int counter = 0;
    mock_a->set_connect_order_counter(&counter);
    mock_b->set_connect_order_counter(&counter);

    atl::Vector<HostId> peers_a;
    peers_a.push_back(HOST_A);
    atl::Vector<HostId> peers_b;
    peers_b.push_back(HOST_B);

    // B listed first this time
    LinkRoute routes[] = {
        {.link = mock_b, .peers = atl::move(peers_b)},
        {.link = mock_a, .peers = atl::move(peers_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 2));

    HostId to_connect[] = {HOST_A, HOST_B};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 2)));

    ASSERT_EQ(mock_b->get_connect_order(), 0);
    ASSERT_EQ(mock_a->get_connect_order(), 1);
}

TEST_CASE(composite_connect_passes_only_direct_peers_not_indirect)
{
    // 3-host: LOCAL(0) direct to HUB(1), indirect to LINUX(3) via BFS
    constexpr HostId LOCAL = 0;
    constexpr HostId HUB = 1;
    constexpr HostId LINUX = 3;

    auto mock = atl::make_rc<mocks::MockMessageLink>(HUB);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(HUB);

    LinkRoute routes[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    TopologyEdge topology[] = {
        {LOCAL, HUB},
        {HUB, LINUX},
    };

    MessageRouter composite(
        LOCAL, atl::Span<const LinkRoute>(routes, 1), atl::Span<const TopologyEdge>(topology, 2)
    );

    // LINUX is routable (BFS), so validation passes
    HostId to_connect[] = {HUB, LINUX};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 2)));

    // Mock only received HUB (direct peer), NOT LINUX (indirect)
    ASSERT_EQ(mock->get_connect_peers().size(), size_t{1});
    ASSERT_EQ(mock->get_connect_peers()[0], HUB);
}

TEST_CASE(composite_connect_validate_only_returns_false_for_unroutable)
{
    constexpr HostId HOST_A = 1;
    constexpr HostId LOCAL = 0;
    constexpr HostId UNKNOWN = 99;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(HOST_A);
    mock_a->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers_a;
    peers_a.push_back(HOST_A);

    LinkRoute routes[] = {
        {.link = mock_a, .peers = atl::move(peers_a)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes, 1));

    HostId to_connect[] = {HOST_A, UNKNOWN};
    ASSERT_FALSE(composite.connect(atl::Span<const HostId>(to_connect, 2)));

    // Since validation fails early, connect was NOT called on the mock
    ASSERT_FALSE(mock_a->was_connected());
}

TEST_CASE(composite_two_derive_routes_only_first_claims_neighbors)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId NEIGHBOR = 1;

    auto mock_a = atl::make_rc<mocks::MockMessageLink>(NEIGHBOR);
    auto mock_b = atl::make_rc<mocks::MockMessageLink>(NEIGHBOR);
    mock_a->set_deliver_broadcasts_to_listener(false);
    mock_b->set_deliver_broadcasts_to_listener(false);

    // Two routes with empty peers (both derive-mode)
    LinkRoute routes[] = {{.link = mock_a, .peers = {}}, {.link = mock_b, .peers = {}}};

    TopologyEdge topology[] = {
        {LOCAL, NEIGHBOR},
    };

    MessageRouter composite(
        LOCAL, atl::Span<const LinkRoute>(routes, 2), atl::Span<const TopologyEdge>(topology, 1)
    );

    // Message routes to NEIGHBOR via first mock (the derive-route winner)
    DataMessage msg{};
    msg.dest_host = NEIGHBOR;
    msg.source_host = LOCAL;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_a->get_sent_data_messages().size(), size_t{1});
    ASSERT_EQ(mock_b->get_sent_data_messages().size(), size_t{0});

    // Connect: only first mock gets connected (second has empty direct_peers)
    HostId to_connect[] = {NEIGHBOR};
    ASSERT_TRUE(composite.connect(atl::Span<const HostId>(to_connect, 1)));
    ASSERT_TRUE(mock_a->was_connected());
    ASSERT_FALSE(mock_b->was_connected());
}

// =============================================================================
// Item 2: NodeInfo routing via manager_host
// =============================================================================

TEST_CASE(composite_node_info_no_pm_routes_to_manager_host)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId MANAGER = 1;

    auto mock_mgr = atl::make_rc<mocks::MockMessageLink>(MANAGER);
    mock_mgr->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(MANAGER);

    LinkRoute routes_arr[] = {
        {.link = mock_mgr, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1), {}, MANAGER);
    composite.set_listener(nullptr, nullptr);

    NodeInfoMessage msg{};
    msg.source_host = LOCAL;
    msg.chain_id = 1;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock_mgr->get_sent_node_info_messages().size(), size_t{1});
    ASSERT_EQ(mock_mgr->get_sent_node_info_messages()[0].source_host, LOCAL);
}

TEST_CASE(composite_node_info_with_pm_delivers_locally_not_forwarded)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId MANAGER = 1;

    auto mock_mgr = atl::make_rc<mocks::MockMessageLink>(MANAGER);
    mock_mgr->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(MANAGER);

    LinkRoute routes_arr[] = {
        {.link = mock_mgr, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1), {}, MANAGER);

    MockPipelineHandler pipeline_handler;
    composite.set_listener(nullptr, &pipeline_handler);

    NodeInfoMessage msg{};
    msg.source_host = LOCAL;
    msg.chain_id = 1;

    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(pipeline_handler.node_info_messages.size(), size_t{1});
    ASSERT_EQ(mock_mgr->get_sent_node_info_messages().size(), size_t{0});
}

TEST_CASE(composite_node_info_relay_proxy_routes_to_manager)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId MANAGER = 1;
    constexpr HostId LEAF = 2;

    auto mock_mgr = atl::make_rc<mocks::MockMessageLink>(MANAGER);
    auto mock_leaf = atl::make_rc<mocks::MockMessageLink>(LEAF);
    mock_mgr->set_deliver_broadcasts_to_listener(false);
    mock_leaf->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers_mgr;
    peers_mgr.push_back(MANAGER);
    atl::Vector<HostId> peers_leaf;
    peers_leaf.push_back(LEAF);

    LinkRoute routes_arr[] = {
        {.link = mock_mgr, .peers = atl::move(peers_mgr)},
        {.link = mock_leaf, .peers = atl::move(peers_leaf)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 2), {}, MANAGER);
    composite.set_listener(nullptr, nullptr);

    NodeInfoMessage msg{};
    msg.source_host = LEAF;
    msg.chain_id = 3;

    mock_leaf->inject_node_info_message(msg);
    composite.poll();

    ASSERT_EQ(mock_mgr->get_sent_node_info_messages().size(), size_t{1});
    ASSERT_EQ(mock_mgr->get_sent_node_info_messages()[0].source_host, LEAF);
}

TEST_CASE(composite_node_info_unroutable_manager_returns_false)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId MANAGER = 5;
    constexpr HostId PEER = 1;

    auto mock_peer = atl::make_rc<mocks::MockMessageLink>(PEER);
    mock_peer->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(PEER);

    LinkRoute routes_arr[] = {
        {.link = mock_peer, .peers = atl::move(peers)},
    };

    // manager_host=5 is not in the route map
    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1), {}, MANAGER);
    composite.set_listener(nullptr, nullptr);

    NodeInfoMessage msg{};
    msg.source_host = LOCAL;
    ASSERT_FALSE(composite.send(msg));
}

// =============================================================================
// Item 1: route_unicast parity (Data / SetParam / Tap)
// =============================================================================

TEST_CASE(composite_route_unicast_data_remote)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    DataMessage msg{};
    msg.dest_host = REMOTE;
    msg.source_host = LOCAL;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock->get_sent_data_messages().size(), size_t{1});
}

TEST_CASE(composite_route_unicast_data_self_delivers_locally)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    DataMessage msg{};
    msg.dest_host = LOCAL;
    msg.source_host = REMOTE;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(host_handler.data_messages.size(), size_t{1});
    ASSERT_EQ(mock->get_sent_data_messages().size(), size_t{0});
}

TEST_CASE(composite_route_unicast_set_param_remote)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    SetParamMessage msg{};
    msg.dest_host = REMOTE;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock->get_sent_set_param_messages().size(), size_t{1});
}

TEST_CASE(composite_route_unicast_set_param_self_delivers_locally)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    SetParamMessage msg{};
    msg.dest_host = LOCAL;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(host_handler.set_param_messages.size(), size_t{1});
    ASSERT_EQ(mock->get_sent_set_param_messages().size(), size_t{0});
}

TEST_CASE(composite_route_unicast_tap_remote)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    TapMessage msg{};
    msg.dest_host = REMOTE;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(mock->get_sent_tap_messages().size(), size_t{1});
}

TEST_CASE(composite_route_unicast_tap_self_delivers_locally)
{
    constexpr HostId LOCAL = 0;
    constexpr HostId REMOTE = 1;

    auto mock = atl::make_rc<mocks::MockMessageLink>(REMOTE);
    mock->set_deliver_broadcasts_to_listener(false);

    atl::Vector<HostId> peers;
    peers.push_back(REMOTE);

    LinkRoute routes_arr[] = {
        {.link = mock, .peers = atl::move(peers)},
    };

    MessageRouter composite(LOCAL, atl::Span<const LinkRoute>(routes_arr, 1));

    MockHostHandler host_handler;
    composite.set_listener(&host_handler, nullptr);

    TapMessage msg{};
    msg.dest_host = LOCAL;
    ASSERT_TRUE(composite.send(msg));
    ASSERT_EQ(host_handler.tap_messages.size(), size_t{1});
    ASSERT_EQ(mock->get_sent_tap_messages().size(), size_t{0});
}

// =============================================================================
// Pipeline validation: manager_host
// =============================================================================

TEST_CASE(pipeline_validate_rejects_bad_manager_host)
{
    Pipeline pipeline{};
    pipeline.name = "BadManager";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";
    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 1;
    chain.nodes.push_back(n1);
    pipeline.chains.push_back(chain);
    pipeline.manager_host = 99;

    ASSERT_FALSE(pipeline.validate());
}

TEST_CASE(pipeline_validate_accepts_good_manager_host)
{
    Pipeline pipeline{};
    pipeline.name = "GoodManager";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";
    NodeDefinition n1{};
    n1.id = 10;
    n1.host = 1;
    chain.nodes.push_back(n1);
    pipeline.chains.push_back(chain);
    pipeline.manager_host = 1;

    ASSERT_TRUE(pipeline.validate());
}
