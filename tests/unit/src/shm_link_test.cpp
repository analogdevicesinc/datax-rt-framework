/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#if defined(__ZEPHYR__)
#    include "modules/zephyr/shm_link.hpp"
#else
#    include "modules/posix/shm_link.hpp"
#endif

#include <string.h>

#include "atl/vector.hpp"
#include "core/message_codec.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;

namespace {

constexpr HostId HOST_A = 1;
constexpr HostId HOST_B = 2;
constexpr size_t RING_BYTES = 1024;
// Short enough that a test dropping messages stays quick on the VP
constexpr uint32_t SHORT_TIMEOUT_MS = 10;
// ShmLink's packet header: the message_codec type and 3 reserved bytes
constexpr size_t PACKET_HEADER = 4;

// Aligned for any data cache line spsc_pbuf may be built for
alignas(128) uint8_t g_ring_ab[RING_BYTES];
alignas(128) uint8_t g_ring_ba[RING_BYTES];

struct Recorder final : public HostMessageHandler
{
    mutable atl::Vector<ControlMessage> control_msgs;
    mutable atl::Vector<SetParamMessage> set_param_msgs;
    mutable atl::Vector<TapMessage> tap_msgs;
    mutable atl::Vector<uint8_t> block;
    // The first two bytes of every block received
    mutable atl::Vector<uint16_t> tags;
    mutable bool block_aligned = false;
    mutable size_t data_msgs = 0;

    void on_control_message(const ControlMessage& msg) const override
    {
        control_msgs.push_back(msg);
    }

    void on_data_message(const DataMessage& msg) const override
    {
        data_msgs++;
        if (msg.data != nullptr) {
            block_aligned = reinterpret_cast<uintptr_t>(msg.data) % 4 == 0;
            block.resize(msg.buffer_config.total_size());
            memcpy(block.data(), msg.data, block.size());
            tags.push_back(static_cast<uint16_t>((msg.data[0] << 8U) | msg.data[1]));
        }
    }

    void on_set_param_message(const SetParamMessage& msg) const override
    {
        set_param_msgs.push_back(msg);
    }

    void on_tap_message(const TapMessage& msg) const override { tap_msgs.push_back(msg); }
};

struct PipelineRecorder final : public PipelineMessageHandler
{
    mutable atl::Vector<NodeInfoMessage> node_info_msgs;

    void on_node_info(const NodeInfoMessage& msg) const override { node_info_msgs.push_back(msg); }
};

ShmLink make_link(HostId host, uint8_t* tx, uint8_t* rx, size_t bytes)
{
    const auto tx_address = reinterpret_cast<uintptr_t>(tx);
    const auto rx_address = reinterpret_cast<uintptr_t>(rx);
#if defined(__ZEPHYR__)
    return {host, HOST_A, tx_address, rx_address, bytes};
#else
    // The rings are this process's memory, not /dev/mem
    return {host, HOST_A, tx_address, rx_address, bytes, nullptr};
#endif
}

// One core's view: writes a→b, reads b→a; the other swaps them. A is the manager.
struct Pair
{
    ShmLink a = make_link(HOST_A, g_ring_ab, g_ring_ba, RING_BYTES);
    ShmLink b = make_link(HOST_B, g_ring_ba, g_ring_ab, RING_BYTES);
    Recorder rec_a;
    Recorder rec_b;
    PipelineRecorder pipe_a;

    Pair()
    {
        memset(g_ring_ab, 0, sizeof(g_ring_ab));
        memset(g_ring_ba, 0, sizeof(g_ring_ba));
        a.set_listener(&rec_a, &pipe_a);
        b.set_listener(&rec_b, nullptr);
        // One thread connects both ends, one after the other
        a.set_connect_timeout(0);
        b.set_connect_timeout(0);
    }

    void connect()
    {
        const HostId peers_a[] = {HOST_B};
        const HostId peers_b[] = {HOST_A};
        ASSERT_TRUE(a.connect({peers_a, 1}));
        ASSERT_TRUE(b.connect({peers_b, 1}));
    }
};

DataMessage data_message(uint8_t* block, uint32_t elements)
{
    return DataMessage{
        .source_host = HOST_A,
        .dest_host = HOST_B,
        .dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0},
        .buffer_config = {.elements_per_channel = elements, .element_size = 4, .channels_count = 1},
        .data = block,
    };
}

// The largest Data block, in 4-byte elements, ShmLink sends over g_ring_ab
uint32_t max_elements()
{
    // spsc_pbuf's `len`, the size of its data area, is the ring's first word
    uint32_t len = 0;
    memcpy(&len, g_ring_ab, sizeof(len));
    const size_t max_packet = len / 2 - 2 * sizeof(uint32_t);
    uint8_t byte = 0;
    const size_t header = PACKET_HEADER + message_codec::max_size(data_message(&byte, 0));
    return static_cast<uint32_t>((max_packet - header) / 4);
}

} // namespace

TEST_CASE(shm_link_delivers_once_the_peer_ring_is_up)
{
    Pair pair;
    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    ASSERT_TRUE(pair.b.connect({peers_b, 1}));
    pair.b.poll(); // a hasn't initialised its ring yet

    ASSERT_TRUE(pair.a.connect({peers_a, 1}));
    uint8_t block[16];
    for (size_t i = 0; i < sizeof(block); i++) {
        block[i] = static_cast<uint8_t>(i * 3U);
    }
    ASSERT_TRUE(pair.a.send(data_message(block, 4)));
    ControlMessage start{.command = ControlCommand::START};
    start.dest_host = atl::Some(HOST_B);
    ASSERT_TRUE(pair.a.send(start));
    pair.b.poll();

    ASSERT_EQ(pair.rec_b.data_msgs, 1U);
    ASSERT_EQ(pair.rec_b.block.size(), sizeof(block));
    ASSERT_EQ(memcmp(pair.rec_b.block.data(), block, sizeof(block)), 0);
    ASSERT_TRUE(pair.rec_b.block_aligned);
    ASSERT_EQ(pair.rec_b.control_msgs.size(), 1U);
    ASSERT_TRUE(pair.rec_b.control_msgs[0].command == ControlCommand::START);
}

TEST_CASE(shm_link_wraps_around_the_ring)
{
    Pair pair;
    pair.connect();

    // ~130-byte packets in a 1 KiB ring: the indices wrap every few sends
    uint8_t block[100];
    for (uint8_t round = 0; round < 40; round++) {
        memset(block, round, sizeof(block));
        ASSERT_TRUE(pair.a.send(data_message(block, sizeof(block) / 4)));
        pair.b.poll();
        ASSERT_EQ(pair.rec_b.block[0], round);
        ASSERT_EQ(pair.rec_b.block[sizeof(block) - 1], round);
    }
    ASSERT_EQ(pair.rec_b.data_msgs, 40U);
}

TEST_CASE(shm_link_rejects_a_packet_over_the_bound)
{
    Pair pair;
    pair.connect();

    // On an empty ring at offset 0 a looser bound would let this through
    uint8_t block[RING_BYTES / 2];
    const uint32_t max = max_elements();
    ASSERT_FALSE(pair.a.send(data_message(block, max + 1)));
    ASSERT_TRUE(pair.a.send(data_message(block, max)));
}

TEST_CASE(shm_link_sends_the_largest_packet_from_any_offset)
{
    Pair pair;
    pair.a.set_write_timeout(SHORT_TIMEOUT_MS);
    pair.connect();

    // A filler of varying size moves the empty ring's indices before each largest packet; one
    // that couldn't fit would wait out the timeout and fail
    uint8_t block[RING_BYTES / 2];
    const uint32_t max = max_elements();
    constexpr uint32_t rounds = RING_BYTES / 4;
    for (uint32_t round = 0; round < rounds; round++) {
        block[0] = 0;
        block[1] = static_cast<uint8_t>(round);
        ASSERT_TRUE(pair.a.send(data_message(block, round % 16 + 1)));
        pair.b.poll();
        block[0] = 1;
        ASSERT_TRUE(pair.a.send(data_message(block, max)));
        pair.b.poll();
    }
    ASSERT_EQ(pair.rec_b.data_msgs, 2 * rounds);
    ASSERT_EQ(pair.rec_b.block.size(), max * 4U);
}

TEST_CASE(shm_link_drains_its_rx_while_the_tx_ring_is_full)
{
    Pair pair;
    pair.a.set_write_timeout(SHORT_TIMEOUT_MS);
    pair.connect();

    ControlMessage start{.command = ControlCommand::START};
    start.dest_host = atl::Some(HOST_A);
    ASSERT_TRUE(pair.b.send(start));

    // b isn't polling: fill a→b until a send times out. Waiting, a reads b's message.
    uint8_t block[100];
    uint8_t sent = 0;
    while (true) {
        block[0] = 0;
        block[1] = sent;
        if (!pair.a.send(data_message(block, sizeof(block) / 4))) {
            break;
        }
        sent++;
        ASSERT_LT(sent, 64U);
    }
    ASSERT_GT(sent, 1U);
    ASSERT_EQ(pair.rec_a.control_msgs.size(), 1U);
    ASSERT_TRUE(pair.rec_a.control_msgs[0].command == ControlCommand::START);

    // Several packets in the ring, the dropped one isn't among them, and the stream goes on
    pair.b.poll();
    ASSERT_EQ(pair.rec_b.data_msgs, sent);
    block[1] = sent;
    ASSERT_TRUE(pair.a.send(data_message(block, sizeof(block) / 4)));
    pair.b.poll();
    ASSERT_EQ(pair.rec_b.tags.size(), sent + 1U);
    for (size_t i = 0; i < pair.rec_b.tags.size(); i++) {
        ASSERT_EQ(pair.rec_b.tags[i], i);
    }
}

TEST_CASE(shm_link_concurrent_senders)
{
    Pair pair;
    pair.connect();

    // Two threads send through a ring that holds a few packets at a time while this one drains
    constexpr uint8_t per_thread = 50;
    auto sender = [&](uint8_t id) {
        uint8_t block[100] = {};
        block[0] = id;
        for (uint8_t seq = 0; seq < per_thread; seq++) {
            block[1] = seq;
            block[sizeof(block) - 1] = static_cast<uint8_t>(id ^ seq);
            if (!pair.a.send(data_message(block, sizeof(block) / 4))) {
                return false;
            }
        }
        return true;
    };
    auto first = Thread::spawn([&]() { return sender(1); });
    auto second = Thread::spawn([&]() { return sender(2); });

    for (uint32_t waited_ms = 0;
         pair.rec_b.tags.size() < size_t{2} * per_thread && waited_ms < 5000;
         waited_ms++) {
        pair.b.poll();
        Thread::sleep_ms(1);
    }
    const atl::Option<bool> ok_first = first.join();
    const atl::Option<bool> ok_second = second.join();
    ASSERT_TRUE(ok_first.is_some() && ok_first.get_unsafe());
    ASSERT_TRUE(ok_second.is_some() && ok_second.get_unsafe());

    // Each thread's blocks arrive whole and in order
    ASSERT_EQ(pair.rec_b.tags.size(), 2U * per_thread);
    uint8_t next[3] = {};
    for (auto tag : pair.rec_b.tags) {
        const auto id = static_cast<uint8_t>(tag >> 8U);
        ASSERT_TRUE(id == 1 || id == 2);
        ASSERT_EQ(tag & 0xFFU, next[id]);
        next[id]++;
    }
    ASSERT_EQ(
        pair.rec_b.block[99], static_cast<uint8_t>(pair.rec_b.block[0] ^ pair.rec_b.block[1])
    );
}

TEST_CASE(shm_link_ignores_a_peer_ring_of_another_size)
{
    memset(g_ring_ab, 0, sizeof(g_ring_ab));
    memset(g_ring_ba, 0, sizeof(g_ring_ba));
    ShmLink a = make_link(HOST_A, g_ring_ab, g_ring_ba, RING_BYTES);
    ShmLink b = make_link(HOST_B, g_ring_ba, g_ring_ab, RING_BYTES / 2);
    Recorder rec_b;
    b.set_listener(&rec_b, nullptr);
    a.set_connect_timeout(0);
    b.set_connect_timeout(0);
    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    ASSERT_TRUE(a.connect({peers_a, 1}));
    ASSERT_TRUE(b.connect({peers_b, 1}));

    ControlMessage start{.command = ControlCommand::START};
    start.dest_host = atl::Some(HOST_B);
    ASSERT_TRUE(a.send(start));
    b.poll();
    b.poll();
    ASSERT_EQ(rec_b.control_msgs.size(), 0U);
}

TEST_CASE(shm_link_broadcast_control_reaches_both_hosts)
{
    Pair pair;
    pair.connect();

    ControlMessage stop{.command = ControlCommand::STOP};
    ASSERT_TRUE(pair.a.send(stop));
    pair.b.poll();

    ASSERT_EQ(pair.rec_a.control_msgs.size(), 1U);
    ASSERT_EQ(pair.rec_b.control_msgs.size(), 1U);
    ASSERT_TRUE(pair.rec_b.control_msgs[0].command == ControlCommand::STOP);
}

TEST_CASE(shm_link_set_param_and_tap_roundtrip)
{
    Pair pair;
    pair.connect();

    SetParamMessage param{};
    param.dest_host = HOST_B;
    param.chain_id = 2;
    param.node_id = 42;
    param.param.name = atl::String("gain");
    param.param.value = atl::String("3.14");
    ASSERT_TRUE(pair.a.send(param));

    TapMessage tap{};
    tap.dest_host = HOST_B;
    tap.tapped_segment = {.host = HOST_B, .chain = 1, .occurrence = 2};
    tap.tap = atl::Some(
        TapConfig{.node_id = 7, .segment = {.host = HOST_A, .chain = 1, .occurrence = 0}}
    );
    ASSERT_TRUE(pair.a.send(tap));
    pair.b.poll();

    ASSERT_EQ(pair.rec_b.set_param_msgs.size(), 1U);
    const auto& rx_param = pair.rec_b.set_param_msgs[0];
    ASSERT_EQ(rx_param.node_id, 42U);
    ASSERT_EQ(memcmp(rx_param.param.name.c_str(), "gain", 4), 0);
    ASSERT_EQ(memcmp(rx_param.param.value.c_str(), "3.14", 4), 0);

    ASSERT_EQ(pair.rec_b.tap_msgs.size(), 1U);
    const auto& rx_tap = pair.rec_b.tap_msgs[0];
    ASSERT_EQ(rx_tap.tapped_segment.occurrence, 2U);
    ASSERT_TRUE(rx_tap.tap.is_some());
    ASSERT_EQ(rx_tap.tap.get_unsafe().node_id, 7U);
}

TEST_CASE(shm_link_node_info_reaches_the_manager)
{
    Pair pair;
    pair.connect();

    NodeInfoMessage msg{};
    msg.source_host = HOST_B;
    msg.chain_id = 1;
    NodeInfo node{};
    node.node_id = 10;
    node.node_name = atl::String("biquad");
    ParamInfo info{};
    info.name = atl::String("freq");
    info.values.push_back(atl::String("1000"));
    node.params.push_back(atl::move(info));
    msg.nodes.push_back(atl::move(node));

    ASSERT_TRUE(pair.b.send(msg));
    pair.a.poll();

    ASSERT_EQ(pair.pipe_a.node_info_msgs.size(), 1U);
    const auto& rx = pair.pipe_a.node_info_msgs[0];
    ASSERT_EQ(rx.source_host, HOST_B);
    ASSERT_EQ(rx.nodes.size(), 1U);
    ASSERT_EQ(rx.nodes[0].node_id, 10U);
    ASSERT_EQ(memcmp(rx.nodes[0].node_name.c_str(), "biquad", 6), 0);
    ASSERT_EQ(rx.nodes[0].params.size(), 1U);
    ASSERT_EQ(memcmp(rx.nodes[0].params[0].values[0].c_str(), "1000", 4), 0);
}

#if !defined(__ZEPHYR__)

namespace {

uint32_t word_at(const uint8_t* ring, size_t offset)
{
    uint32_t value = 0;
    memcpy(&value, ring + offset, sizeof(value));
    return value;
}

void put_word(uint8_t* ring, size_t offset, uint32_t value)
{
    memcpy(ring + offset, &value, sizeof(value));
}

// Zephyr's spsc_pbuf with SPSC_PBUF_CACHE and a 32-byte line: len, flags, rd_idx, then wr_idx
// on the next line and the data after it
constexpr size_t WR_IDX = 32;
constexpr size_t DATA = 36;

} // namespace

TEST_CASE(shm_link_lays_its_ring_out_like_spsc_pbuf)
{
    static_assert(ShmLink::RING_LINE == 32);
    Pair pair;
    pair.connect();
    ASSERT_EQ(word_at(g_ring_ab, 0), RING_BYTES - DATA);
    ASSERT_EQ(word_at(g_ring_ab, 4), 1U);
    ASSERT_EQ(word_at(g_ring_ab, 8), 0U);
    ASSERT_EQ(word_at(g_ring_ab, WR_IDX), 0U);

    ControlMessage start{.command = ControlCommand::START};
    start.dest_host = atl::Some(HOST_B);
    ASSERT_TRUE(pair.a.send(start));

    // One packet: its big-endian length, then the codec type and 3 reserved bytes
    const size_t len = (static_cast<size_t>(g_ring_ab[DATA]) << 8U) | g_ring_ab[DATA + 1];
    uint8_t encoded[64];
    ASSERT_LE(message_codec::max_size(start), sizeof(encoded));
    ASSERT_EQ(len, PACKET_HEADER + message_codec::serialize(start, encoded));
    ASSERT_EQ(g_ring_ab[DATA + 4], static_cast<uint8_t>(message_codec::type_of(start)));
    ASSERT_EQ(word_at(g_ring_ab, WR_IDX), (4 + len + 3) & ~size_t{3});

    pair.b.poll();
    ASSERT_EQ(word_at(g_ring_ab, 8), word_at(g_ring_ab, WR_IDX));
}

TEST_CASE(shm_link_reads_a_ring_the_peer_wrapped)
{
    Pair pair;
    pair.connect();

    // b's peer padded the tail of its ring with 0xFF and wrote the packet at the start
    ControlMessage stop{.command = ControlCommand::STOP};
    stop.dest_host = atl::Some(HOST_A);
    const uint32_t tail = RING_BYTES - DATA - 8;
    uint8_t* data = g_ring_ba + DATA;
    data[4] = static_cast<uint8_t>(message_codec::type_of(stop));
    const auto payload = static_cast<uint32_t>(
        PACKET_HEADER + message_codec::serialize(stop, data + 4 + PACKET_HEADER)
    );
    data[0] = static_cast<uint8_t>(payload >> 8U);
    data[1] = static_cast<uint8_t>(payload);
    data[tail] = 0xFF;
    put_word(g_ring_ba, 8, tail);
    put_word(g_ring_ba, WR_IDX, (4 + payload + 3) & ~3U);

    pair.a.poll();
    ASSERT_EQ(pair.rec_a.control_msgs.size(), 1U);
    ASSERT_TRUE(pair.rec_a.control_msgs[0].command == ControlCommand::STOP);
    ASSERT_EQ(word_at(g_ring_ba, 8), word_at(g_ring_ba, WR_IDX));
}

#endif

TEST_CASE(shm_link_connect_waits_for_the_peer_ring)
{
    Pair pair;
    pair.a.set_connect_timeout(SHORT_TIMEOUT_MS);
    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    ASSERT_FALSE(pair.a.connect({peers_a, 1})); // b hasn't initialised its ring

    pair.b.set_connect_timeout(SHORT_TIMEOUT_MS);
    ASSERT_TRUE(pair.b.connect({peers_b, 1})); // a's is up from its first try
}

TEST_CASE(shm_link_connect_waits_for_the_peer_by_default)
{
    memset(g_ring_ab, 0, sizeof(g_ring_ab));
    memset(g_ring_ba, 0, sizeof(g_ring_ba));
    ShmLink a = make_link(HOST_A, g_ring_ab, g_ring_ba, RING_BYTES);
    ShmLink b = make_link(HOST_B, g_ring_ba, g_ring_ab, RING_BYTES);
    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    auto waiting = Thread::spawn([&]() { return a.connect({peers_a, 1}); });

    // a waits in connect() until b's ring is up
    Thread::sleep_ms(SHORT_TIMEOUT_MS);
    ASSERT_TRUE(b.connect({peers_b, 1}));
    const atl::Option<bool> connected = waiting.join();
    ASSERT_TRUE(connected.is_some() && connected.get_unsafe());
}
