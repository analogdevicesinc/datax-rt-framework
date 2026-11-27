/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/stream_link.hpp"

#include <string.h>

#include "atl/array.hpp"
#include "atl/memory.hpp"
#include "atl/queue.hpp"
#include "atl/vector.hpp"
#include "core/atomic.hpp"
#include "core/mutex.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"
#include "framework/test_utilities.hpp"
#include "modules/stream_frame_codec.hpp"
#include "modules/stream_port.hpp"
#include "modules/thread_per_task_executor.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// Wire-format helpers
// =============================================================================

namespace {

enum WireType : uint8_t
{
    WT_CONTROL = 0,
    WT_DATA = 1,
    WT_SET_PARAM = 2,
    WT_TAP = 3,
    WT_NODE_INFO = 4,
    WT_HELLO = 5,
    WT_HELLO_ACK = 6,
    WT_CREDIT = 7,
};

atl::Vector<uint8_t> build_frame(uint8_t type, const uint8_t* payload, size_t len)
{
    atl::Vector<uint8_t> f;
    f.resize(FrameCodec::overhead() + len);
    FrameCodec codec(nullptr);
    codec.build_frame(type, payload, len, f.data());
    return f;
}

void pu16(atl::Vector<uint8_t>& b, uint16_t v)
{
    b.push_back(static_cast<uint8_t>(v));
    b.push_back(static_cast<uint8_t>(v >> 8));
}

void pu32(atl::Vector<uint8_t>& b, uint32_t v)
{
    b.push_back(static_cast<uint8_t>(v));
    b.push_back(static_cast<uint8_t>(v >> 8));
    b.push_back(static_cast<uint8_t>(v >> 16));
    b.push_back(static_cast<uint8_t>(v >> 24));
}

atl::Vector<uint8_t> build_data_payload(
    uint8_t src,
    uint8_t dst,
    uint8_t seg_host,
    uint8_t seg_chain,
    uint16_t occ,
    uint32_t elem,
    uint32_t elem_size,
    uint32_t channels,
    uint8_t layout,
    uint32_t data_len,
    const uint8_t* data
)
{
    atl::Vector<uint8_t> p;
    p.push_back(src);
    p.push_back(dst);
    p.push_back(seg_host);
    p.push_back(seg_chain);
    pu16(p, occ);
    pu32(p, elem);
    pu32(p, elem_size);
    pu32(p, channels);
    p.push_back(layout);
    pu32(p, data_len);
    if (data != nullptr) {
        for (uint32_t i = 0; i < data_len; i++) {
            p.push_back(data[i]);
        }
    }
    return p;
}

// =============================================================================
// FakeStreamPort — O(1) amortized reads via cursor
// =============================================================================

class FakeStreamPort final : public StreamPort
{
public:
    FakeStreamPort() = default;

    void set_peer(FakeStreamPort* peer) { m_peer = peer; }

    bool write(atl::Span<const uint8_t> bytes) override
    {
        if (m_peer) {
            size_t cur = m_peer->m_rx_fifo.size();
            m_peer->m_rx_fifo.resize(cur + bytes.size());
            memcpy(m_peer->m_rx_fifo.data() + cur, bytes.data(), bytes.size());
        }
        return true;
    }

    size_t read_some(atl::Span<uint8_t> dst) override
    {
        size_t available = m_rx_fifo.size() - m_read_pos;
        size_t to_read = (available < dst.size()) ? available : dst.size();

        if (m_throttle > 0 && to_read > m_throttle) {
            to_read = m_throttle;
        }

        memcpy(dst.data(), m_rx_fifo.data() + m_read_pos, to_read);
        m_read_pos += to_read;

        if (m_read_pos > 4096) {
            size_t remaining = m_rx_fifo.size() - m_read_pos;
            memmove(m_rx_fifo.data(), m_rx_fifo.data() + m_read_pos, remaining);
            m_rx_fifo.resize(remaining);
            m_read_pos = 0;
        }

        return to_read;
    }

    void set_throttle(size_t max_bytes_per_read) { m_throttle = max_bytes_per_read; }

    void inject_bytes(const uint8_t* data, size_t len)
    {
        size_t cur = m_rx_fifo.size();
        m_rx_fifo.resize(cur + len);
        memcpy(m_rx_fifo.data() + cur, data, len);
    }

    void inject_frame(uint8_t type, const uint8_t* payload, size_t len)
    {
        atl::Vector<uint8_t> f = build_frame(type, payload, len);
        inject_bytes(f.data(), f.size());
    }

    void inject_raw(const uint8_t* data, size_t len) { inject_bytes(data, len); }

    [[nodiscard]] size_t rx_pending() const { return m_rx_fifo.size() - m_read_pos; }

    [[nodiscard]] bool is_connected() const override { return m_connected; }

    void set_connected(bool connected) { m_connected = connected; }

private:
    atl::Vector<uint8_t> m_rx_fifo;
    size_t m_read_pos = 0;
    FakeStreamPort* m_peer = nullptr;
    size_t m_throttle = 0;
    bool m_connected = true;
};

// =============================================================================
// Listener recorders
// =============================================================================

struct OwnedDataMsg
{
    HostId source_host{};
    HostId dest_host{};
    ChainSegmentId dest_segment{};
    BufferConfig buffer_config{};
    atl::Vector<uint8_t> owned_data;
    uint8_t* data = nullptr;
};

struct RecordingHostHandler final : public HostMessageHandler
{
    mutable atl::Vector<ControlMessage> control_msgs;
    mutable atl::Vector<OwnedDataMsg> data_msgs;
    mutable atl::Vector<SetParamMessage> set_param_msgs;
    mutable atl::Vector<TapMessage> tap_msgs;
    mutable atl::Vector<const uint8_t*> data_ptrs;

    void on_control_message(const ControlMessage& msg) const override
    {
        control_msgs.push_back(msg);
    }

    void on_data_message(const DataMessage& msg) const override
    {
        data_ptrs.push_back(msg.data);

        OwnedDataMsg owned{};
        owned.source_host = msg.source_host;
        owned.dest_host = msg.dest_host;
        owned.dest_segment = msg.dest_segment;
        owned.buffer_config = msg.buffer_config;
        if (msg.data != nullptr) {
            uint32_t sz = msg.buffer_config.total_size();
            owned.owned_data.resize(sz);
            memcpy(owned.owned_data.data(), msg.data, sz);
            owned.data = owned.owned_data.data();
        }
        data_msgs.push_back(atl::move(owned));
    }

    void on_set_param_message(const SetParamMessage& msg) const override
    {
        set_param_msgs.push_back(msg);
    }

    void on_tap_message(const TapMessage& msg) const override { tap_msgs.push_back(msg); }
};

struct RecordingPipelineHandler final : public PipelineMessageHandler
{
    mutable atl::Vector<NodeInfoMessage> node_info_msgs;

    void on_node_info(const NodeInfoMessage& msg) const override { node_info_msgs.push_back(msg); }
};

// =============================================================================
// Test fixture helper
// =============================================================================

static constexpr HostId HOST_A = 1;
static constexpr HostId HOST_B = 2;

struct TestPair
{
    FakeStreamPort* port_a_raw;
    FakeStreamPort* port_b_raw;
    StreamLink link_a;
    StreamLink link_b;
    RecordingHostHandler host_a;
    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_a;
    RecordingPipelineHandler pipeline_b;

    TestPair() :
        port_a_raw(new FakeStreamPort()),
        port_b_raw(new FakeStreamPort()),
        link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a_raw), HOST_B),
        link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b_raw), HOST_B)
    {
        port_a_raw->set_peer(port_b_raw);
        port_b_raw->set_peer(port_a_raw);

        HostId hosts[] = {HOST_A, HOST_B};
        link_a.connect({hosts, 2});
        link_b.connect({hosts, 2});

        link_a.set_listener(&host_a, &pipeline_a);
        link_b.set_listener(&host_b, &pipeline_b);
    }
};

} // namespace

// =============================================================================
// FrameCodec unit tests
// =============================================================================

TEST_CASE(frame_codec_build_and_feed_roundtrip)
{
    struct Recorder : FrameCodec::Listener
    {
        uint8_t last_type = 0xFF;
        atl::Vector<uint8_t> last_payload;
        int count = 0;

        void on_frame(uint8_t type, const uint8_t* payload, size_t len) override
        {
            last_type = type;
            last_payload.resize(len);
            if (len > 0) {
                memcpy(last_payload.data(), payload, len);
            }
            count++;
        }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    uint8_t payload[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t buf[64];
    size_t frame_len = codec.build_frame(0x42, payload, 4, buf);

    ASSERT_EQ(frame_len, FrameCodec::overhead() + 4);

    codec.feed(buf, frame_len);

    ASSERT_EQ(rec.count, 1);
    ASSERT_EQ(rec.last_type, 0x42);
    ASSERT_EQ(rec.last_payload.size(), 4U);
    ASSERT_EQ(memcmp(rec.last_payload.data(), payload, 4), 0);
}

TEST_CASE(frame_codec_zero_length_payload)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;
        uint8_t last_type = 0;
        const uint8_t* last_ptr = reinterpret_cast<const uint8_t*>(1);

        void on_frame(uint8_t type, const uint8_t* payload, size_t len) override
        {
            last_type = type;
            last_ptr = payload;
            count++;
            (void) len;
        }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    uint8_t buf[16];
    size_t frame_len = codec.build_frame(5, nullptr, 0, buf);
    codec.feed(buf, frame_len);

    ASSERT_EQ(rec.count, 1);
    ASSERT_EQ(rec.last_type, 5);
    ASSERT_NULL(rec.last_ptr);
}

TEST_CASE(frame_codec_resync_after_garbage)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;

        void on_frame(uint8_t, const uint8_t*, size_t) override { count++; }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    uint8_t garbage[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xA5, 0x00, 0x12};
    codec.feed(garbage, sizeof(garbage));
    ASSERT_EQ(rec.count, 0);

    uint8_t payload[] = {0xAA, 0xBB};
    uint8_t buf[16];
    size_t frame_len = codec.build_frame(1, payload, 2, buf);
    codec.feed(buf, frame_len);

    ASSERT_EQ(rec.count, 1);
}

TEST_CASE(frame_codec_partial_feeds)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;

        void on_frame(uint8_t, const uint8_t*, size_t) override { count++; }
    };

    uint8_t payload[40];
    for (size_t i = 0; i < sizeof(payload); i++) {
        payload[i] = static_cast<uint8_t>(i * 7U);
    }

    // 3-byte feeds cut each payload copy short and start the second frame mid-chunk; the CRC
    // catches a wrong copy
    const size_t chunks[] = {1, 3};
    for (size_t chunk : chunks) {
        Recorder rec;
        FrameCodec codec(&rec);
        uint8_t buf[128];
        size_t len = codec.build_frame(1, payload, sizeof(payload), buf);
        len += codec.build_frame(2, payload, sizeof(payload), buf + len);

        for (size_t off = 0; off < len; off += chunk) {
            codec.feed(buf + off, (len - off < chunk) ? len - off : chunk);
        }

        ASSERT_EQ(rec.count, 2);
    }
}

TEST_CASE(frame_codec_crc_mismatch_drops)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;

        void on_frame(uint8_t, const uint8_t*, size_t) override { count++; }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    uint8_t payload[] = {0x01, 0x02};
    uint8_t buf[16];
    size_t frame_len = codec.build_frame(1, payload, 2, buf);

    // Corrupt a payload byte
    buf[FrameCodec::payload_offset()] = 0xFF;

    codec.feed(buf, frame_len);
    ASSERT_EQ(rec.count, 0);
}

TEST_CASE(frame_codec_grow_on_demand)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;
        size_t last_len = 0;

        void on_frame(uint8_t, const uint8_t*, size_t len) override
        {
            count++;
            last_len = len;
        }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    // Large payload
    constexpr size_t SZ = 4096;
    atl::Vector<uint8_t> payload;
    payload.resize(SZ);
    for (size_t i = 0; i < SZ; i++) {
        payload[i] = static_cast<uint8_t>(i & 0xFF);
    }

    atl::Vector<uint8_t> buf;
    buf.resize(FrameCodec::overhead() + SZ);
    codec.build_frame(3, payload.data(), SZ, buf.data());
    codec.feed(buf.data(), FrameCodec::overhead() + SZ);

    ASSERT_EQ(rec.count, 1);
    ASSERT_EQ(rec.last_len, SZ);
}

TEST_CASE(crc16_ccitt_known_value)
{
    // "123456789" should produce 0x29B1
    const uint8_t data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    uint16_t crc = crc16_ccitt(data, sizeof(data));
    ASSERT_EQ(crc, 0x29B1U);
}

// =============================================================================
// StreamLink integration tests
// =============================================================================

TEST_CASE(stream_link_control_message_roundtrip)
{
    TestPair p;

    ControlMessage msg{};
    msg.command = ControlCommand::START;
    msg.dest_host = atl::Some(HOST_B);
    msg.chain_id = atl::Some(static_cast<ChainId>(3));

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::START)
    );
    ASSERT_TRUE(p.host_b.control_msgs[0].dest_host.is_some());
    ASSERT_EQ(p.host_b.control_msgs[0].dest_host.get_unsafe(), HOST_B);
    ASSERT_TRUE(p.host_b.control_msgs[0].chain_id.is_some());
    ASSERT_EQ(p.host_b.control_msgs[0].chain_id.get_unsafe(), 3);
}

TEST_CASE(stream_link_control_broadcast)
{
    TestPair p;

    ControlMessage msg{};
    msg.command = ControlCommand::STOP;
    msg.dest_host = atl::None;
    msg.chain_id = atl::None;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_a.control_msgs.size(), 1U);
    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
}

TEST_CASE(stream_link_data_message_roundtrip)
{
    TestPair p;

    uint8_t payload[16];
    for (uint8_t i = 0; i < 16; i++) {
        payload[i] = i * 3;
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 1, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 4, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.data_msgs.size(), 1U);
    const auto& rx = p.host_b.data_msgs[0];
    ASSERT_EQ(rx.source_host, HOST_A);
    ASSERT_EQ(rx.dest_host, HOST_B);
    ASSERT_EQ(rx.dest_segment.host, HOST_B);
    ASSERT_EQ(rx.dest_segment.chain, 1);
    ASSERT_EQ(rx.dest_segment.occurrence, 0U);
    ASSERT_EQ(rx.buffer_config.elements_per_channel, 4U);
    ASSERT_EQ(rx.buffer_config.element_size, 4U);
    ASSERT_EQ(rx.buffer_config.channels_count, 1U);
    ASSERT_NOT_NULL(rx.data);
    ASSERT_EQ(memcmp(rx.data, payload, 16), 0);
}

TEST_CASE(stream_link_data_message_config_only)
{
    TestPair p;

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 1};
    msg.buffer_config = {.elements_per_channel = 8, .element_size = 2, .channels_count = 2};
    msg.data = nullptr;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.data_msgs.size(), 1U);
    ASSERT_NULL(p.host_b.data_msgs[0].data);
    ASSERT_EQ(p.host_b.data_msgs[0].buffer_config.elements_per_channel, 8U);
}

TEST_CASE(stream_link_set_param_roundtrip)
{
    TestPair p;

    SetParamMessage msg{};
    msg.dest_host = HOST_B;
    msg.chain_id = 2;
    msg.node_id = 42;
    msg.param.name = atl::String("gain");
    msg.param.value = atl::String("3.14");
    msg.param.channel = atl::Some(static_cast<ChannelIndex>(1));

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.set_param_msgs.size(), 1U);
    const auto& rx = p.host_b.set_param_msgs[0];
    ASSERT_EQ(rx.dest_host, HOST_B);
    ASSERT_EQ(rx.chain_id, 2);
    ASSERT_EQ(rx.node_id, 42U);
    ASSERT_TRUE(rx.param.channel.is_some());
    ASSERT_EQ(rx.param.channel.get_unsafe(), 1);
    ASSERT_EQ(rx.param.name.size(), 4U);
    ASSERT_EQ(memcmp(rx.param.name.c_str(), "gain", 4), 0);
    ASSERT_EQ(rx.param.value.size(), 4U);
    ASSERT_EQ(memcmp(rx.param.value.c_str(), "3.14", 4), 0);
}

TEST_CASE(stream_link_tap_message_roundtrip)
{
    TestPair p;

    TapMessage msg{};
    msg.dest_host = HOST_B;
    msg.tapped_segment = {.host = HOST_B, .chain = 1, .occurrence = 2};
    msg.tap = atl::Some(
        TapConfig{.node_id = 7, .segment = {.host = HOST_A, .chain = 1, .occurrence = 0}}
    );

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.tap_msgs.size(), 1U);
    const auto& rx = p.host_b.tap_msgs[0];
    ASSERT_EQ(rx.dest_host, HOST_B);
    ASSERT_EQ(rx.tapped_segment.host, HOST_B);
    ASSERT_EQ(rx.tapped_segment.occurrence, 2U);
    ASSERT_TRUE(rx.tap.is_some());
    ASSERT_EQ(rx.tap.get_unsafe().node_id, 7U);
    ASSERT_EQ(rx.tap.get_unsafe().segment.host, HOST_A);
}

TEST_CASE(stream_link_tap_message_clear)
{
    TestPair p;

    TapMessage msg{};
    msg.dest_host = HOST_B;
    msg.tapped_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.tap = atl::None;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.tap_msgs.size(), 1U);
    ASSERT_TRUE(p.host_b.tap_msgs[0].tap.is_none());
}

TEST_CASE(stream_link_node_info_roundtrip)
{
    TestPair p;

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 1;

    NodeInfo node{};
    node.node_id = 10;
    node.node_name = atl::String("biquad");

    ParamInfo param{};
    param.name = atl::String("freq");
    param.values.push_back(atl::String("1000"));
    param.values.push_back(atl::String("2000"));
    node.params.push_back(atl::move(param));

    msg.nodes.push_back(atl::move(node));

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 1U);
    const auto& rx = p.pipeline_b.node_info_msgs[0];
    ASSERT_EQ(rx.source_host, HOST_A);
    ASSERT_EQ(rx.chain_id, 1);
    ASSERT_EQ(rx.nodes.size(), 1U);
    ASSERT_EQ(rx.nodes[0].node_id, 10U);
    ASSERT_EQ(memcmp(rx.nodes[0].node_name.c_str(), "biquad", 6), 0);
    ASSERT_EQ(rx.nodes[0].params.size(), 1U);
    ASSERT_EQ(memcmp(rx.nodes[0].params[0].name.c_str(), "freq", 4), 0);
    ASSERT_EQ(rx.nodes[0].params[0].values.size(), 2U);
    ASSERT_EQ(memcmp(rx.nodes[0].params[0].values[0].c_str(), "1000", 4), 0);
    ASSERT_EQ(memcmp(rx.nodes[0].params[0].values[1].c_str(), "2000", 4), 0);
}

TEST_CASE(stream_link_partial_reads)
{
    TestPair p;

    p.port_b_raw->set_throttle(1);

    ControlMessage msg{};
    msg.command = ControlCommand::LOAD;
    msg.dest_host = atl::Some(HOST_B);
    msg.chain_id = atl::Some(static_cast<ChainId>(5));

    p.link_a.send(msg);

    for (int i = 0; i < 100; i++) {
        p.link_b.poll();
    }

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::LOAD)
    );
}

TEST_CASE(stream_link_coalesced_frames)
{
    TestPair p;

    ControlMessage msg1{};
    msg1.command = ControlCommand::START;
    msg1.dest_host = atl::Some(HOST_B);
    msg1.chain_id = atl::None;

    ControlMessage msg2{};
    msg2.command = ControlCommand::STOP;
    msg2.dest_host = atl::Some(HOST_B);
    msg2.chain_id = atl::Some(static_cast<ChainId>(7));

    p.link_a.send(msg1);
    p.link_a.send(msg2);

    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 2U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::START)
    );
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[1].command),
        static_cast<uint8_t>(ControlCommand::STOP)
    );
}

TEST_CASE(stream_link_resync_after_garbage)
{
    TestPair p;

    uint8_t garbage[] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
    p.port_b_raw->inject_bytes(garbage, sizeof(garbage));

    ControlMessage msg{};
    msg.command = ControlCommand::RESUME;
    msg.dest_host = atl::Some(HOST_B);
    msg.chain_id = atl::None;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::RESUME)
    );
}

TEST_CASE(uart_link_auto_grow_receives_large_frame)
{
    TestPair p;

    constexpr size_t DATA_SIZE = 8192;
    uint8_t payload[DATA_SIZE];
    for (size_t i = 0; i < DATA_SIZE; i++) {
        payload[i] = static_cast<uint8_t>(i & 0xFF);
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2048, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.data_msgs.size(), 1U);
    ASSERT_EQ(p.host_b.data_msgs[0].owned_data.size(), DATA_SIZE);
    ASSERT_EQ(memcmp(p.host_b.data_msgs[0].owned_data.data(), payload, DATA_SIZE), 0);
}

TEST_CASE(stream_link_large_data_message)
{
    TestPair p;

    p.port_b_raw->set_throttle(256);

    constexpr size_t DATA_SIZE = 1024;
    uint8_t payload[DATA_SIZE];
    for (size_t i = 0; i < DATA_SIZE; i++) {
        payload[i] = static_cast<uint8_t>(i & 0xFF);
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 256, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    p.link_a.send(msg);

    for (int i = 0; i < 200 && p.host_b.data_msgs.empty(); i++) {
        p.link_b.poll();
    }

    ASSERT_EQ(p.host_b.data_msgs.size(), 1U);
    ASSERT_NOT_NULL(p.host_b.data_msgs[0].data);
    ASSERT_EQ(memcmp(p.host_b.data_msgs[0].data, payload, DATA_SIZE), 0);
}

TEST_CASE(stream_link_loopback_data_to_self)
{
    TestPair p;

    uint8_t payload[4] = {1, 2, 3, 4};
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_A;
    msg.dest_segment = {.host = HOST_A, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 1, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    p.link_a.send(msg);

    ASSERT_EQ(p.host_a.data_msgs.size(), 1U);
    ASSERT_EQ(p.port_b_raw->rx_pending(), 0U);
}

TEST_CASE(stream_link_set_param_loopback)
{
    TestPair p;

    SetParamMessage msg{};
    msg.dest_host = HOST_A;
    msg.chain_id = 0;
    msg.node_id = 1;
    msg.param.name = atl::String("x");
    msg.param.value = atl::String("y");

    p.link_a.send(msg);

    ASSERT_EQ(p.host_a.set_param_msgs.size(), 1U);
    ASSERT_EQ(p.port_b_raw->rx_pending(), 0U);
}

TEST_CASE(stream_link_rx_allocation_free)
{
    auto* port_a = new FakeStreamPort();
    auto* port_b = new FakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);

    link_a.set_flow_window(1000);

    HostId hosts[] = {HOST_A, HOST_B};
    link_a.connect({hosts, 2});
    link_b.connect({hosts, 2});

    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_b;
    link_b.set_listener(&host_b, &pipeline_b);

    constexpr int N = 8;
    uint8_t payload[16];
    for (uint8_t i = 0; i < 16; i++) {
        payload[i] = static_cast<uint8_t>(i + 1);
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 4, .element_size = 4, .channels_count = 1};

    for (int i = 0; i < N; i++) {
        msg.data = payload;
        ASSERT_TRUE(link_a.send(msg));
    }

    link_b.poll();

    ASSERT_EQ(host_b.data_msgs.size(), static_cast<size_t>(N));
    ASSERT_EQ(host_b.data_ptrs.size(), static_cast<size_t>(N));
    ASSERT_NOT_NULL(host_b.data_ptrs[0]);

    for (size_t i = 1; i < host_b.data_ptrs.size(); i++) {
        ASSERT_EQ(host_b.data_ptrs[i], host_b.data_ptrs[0]);
    }

    for (const auto& rx : host_b.data_msgs) {
        ASSERT_EQ(memcmp(rx.data, payload, 16), 0);
    }
}

// =============================================================================
// Handshake
// =============================================================================

namespace {

class LockedFakeStreamPort final : public StreamPort
{
public:
    void set_peer(LockedFakeStreamPort* peer) { m_peer = peer; }

    bool write(atl::Span<const uint8_t> bytes) override
    {
        if (m_peer) {
            auto guard = m_peer->m_rx_fifo.lock();
            size_t cur = guard->size();
            guard->resize(cur + bytes.size());
            memcpy(guard->data() + cur, bytes.data(), bytes.size());
        }
        return true;
    }

    size_t read_some(atl::Span<uint8_t> dst) override
    {
        auto guard = m_rx_fifo.lock();
        size_t available = guard->size() - m_read_pos;
        size_t to_read = (available < dst.size()) ? available : dst.size();
        memcpy(dst.data(), guard->data() + m_read_pos, to_read);
        m_read_pos += to_read;

        if (m_read_pos > 4096) {
            size_t remaining = guard->size() - m_read_pos;
            memmove(guard->data(), guard->data() + m_read_pos, remaining);
            guard->resize(remaining);
            m_read_pos = 0;
        }

        return to_read;
    }

private:
    Mutex<atl::Vector<uint8_t>> m_rx_fifo{};
    size_t m_read_pos = 0;
    LockedFakeStreamPort* m_peer = nullptr;
};

} // namespace

TEST_CASE(stream_link_handshake_succeeds)
{
    auto* port_a = new LockedFakeStreamPort();
    auto* port_b = new LockedFakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);
    link_a.set_handshake_timeout(5000);
    link_b.set_handshake_timeout(5000);
    link_a.set_drain_duration(0);
    link_b.set_drain_duration(0);

    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};

    auto handle_b = Thread::spawn([&]() { return link_b.connect({peers_b, 1}); });
    bool ok_a = link_a.connect({peers_a, 1});
    atl::Option<bool> ok_b = handle_b.join();

    ASSERT_TRUE(ok_a);
    ASSERT_TRUE(ok_b.is_some());
    ASSERT_TRUE(ok_b.get_unsafe());
}

TEST_CASE(stream_link_handshake_times_out_without_peer)
{
    auto* port = new FakeStreamPort();
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);
    link.set_handshake_timeout(5);
    link.set_drain_duration(0);

    const HostId peers[] = {HOST_B};
    ASSERT_FALSE(link.connect({peers, 1}));
}

TEST_CASE(stream_link_handshake_survives_stray_sync)
{
    auto* port = new FakeStreamPort();
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);
    link.set_handshake_timeout(50);
    link.set_drain_duration(0);

    // A sync left over from a tty echo: the next HELLO completes its header with a length of
    // 0x5AA5, which would swallow the peer's next ~23 KB
    const uint8_t sync[] = {0xA5, 0x5A};
    port->inject_raw(sync, sizeof(sync));
    port->inject_frame(5 /* Hello */, nullptr, 0);
    port->inject_frame(5 /* Hello */, nullptr, 0);
    port->inject_frame(6 /* HelloAck */, nullptr, 0);

    const HostId peers[] = {HOST_B};
    ASSERT_TRUE(link.connect({peers, 1}));
}

TEST_CASE(stream_link_handshake_keeps_frames_read_with_the_ack)
{
    auto* port = new FakeStreamPort();
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);
    link.set_handshake_timeout(50);
    link.set_drain_duration(0);
    RecordingHostHandler host;
    link.set_listener(&host, nullptr);

    // A peer that is up sends right after its ACK: the same read can carry both
    port->inject_frame(5 /* Hello */, nullptr, 0);
    port->inject_frame(6 /* HelloAck */, nullptr, 0);
    const uint8_t start[] = {static_cast<uint8_t>(ControlCommand::START), 0, 0};
    port->inject_frame(0 /* Control */, start, sizeof(start));

    const HostId peers[] = {HOST_B};
    ASSERT_TRUE(link.connect({peers, 1}));
    ASSERT_EQ(host.control_msgs.size(), 1U);
}

TEST_CASE(stream_link_handshake_disabled_by_default)
{
    auto* port = new FakeStreamPort();
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);

    const HostId peers[] = {HOST_B};
    ASSERT_TRUE(link.connect({peers, 1}));
}

// =============================================================================
// Flow control
// =============================================================================

TEST_CASE(stream_link_flow_control_blocks_until_credit)
{
    auto* port_a = new LockedFakeStreamPort();
    auto* port_b = new LockedFakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);

    link_a.set_flow_window(1);
    link_a.set_handshake_timeout(5000);
    link_b.set_handshake_timeout(5000);
    link_a.set_drain_duration(0);
    link_b.set_drain_duration(0);

    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_b;
    link_b.set_listener(&host_b, &pipeline_b);

    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    auto handle_b = Thread::spawn([&]() { return link_b.connect({peers_b, 1}); });
    ASSERT_TRUE(link_a.connect({peers_a, 1}));
    ASSERT_TRUE(handle_b.join().get_or(false));

    constexpr int N = 16;
    uint8_t payload[8];
    for (uint8_t i = 0; i < 8; i++) {
        payload[i] = static_cast<uint8_t>(0xF0 + i);
    }

    auto poller = Thread::spawn([&]() {
        while (host_b.data_msgs.size() < static_cast<size_t>(N)) {
            link_b.poll();
            Thread::sleep_ms(1);
        }
        return true;
    });

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};

    for (int i = 0; i < N; i++) {
        msg.data = payload;
        ASSERT_TRUE(link_a.send(msg));
    }

    ASSERT_TRUE(poller.join().get_or(false));

    ASSERT_EQ(host_b.data_msgs.size(), static_cast<size_t>(N));
    for (const auto& rx : host_b.data_msgs) {
        ASSERT_NOT_NULL(rx.data);
        ASSERT_EQ(memcmp(rx.data, payload, 8), 0);
    }
}

// =============================================================================
// CRC integrity
// =============================================================================

TEST_CASE(stream_link_crc_valid_frame_dispatches)
{
    TestPair p;

    atl::Vector<uint8_t> ctrl;
    ctrl.push_back(static_cast<uint8_t>(ControlCommand::START));
    ctrl.push_back(1);
    ctrl.push_back(HOST_B);
    ctrl.push_back(0);

    p.port_b_raw->inject_frame(WT_CONTROL, ctrl.data(), ctrl.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::START)
    );
}

TEST_CASE(stream_link_crc_flipped_payload_dropped_and_recovers)
{
    TestPair p;

    atl::Vector<uint8_t> ctrl;
    ctrl.push_back(static_cast<uint8_t>(ControlCommand::START));
    ctrl.push_back(1);
    ctrl.push_back(HOST_B);
    ctrl.push_back(0);

    atl::Vector<uint8_t> frame = build_frame(WT_CONTROL, ctrl.data(), ctrl.size());
    frame[FrameCodec::payload_offset()] = static_cast<uint8_t>(ControlCommand::STOP);
    p.port_b_raw->inject_raw(frame.data(), frame.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 0U);

    ctrl[0] = static_cast<uint8_t>(ControlCommand::RESUME);
    p.port_b_raw->inject_frame(WT_CONTROL, ctrl.data(), ctrl.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(
        static_cast<uint8_t>(p.host_b.control_msgs[0].command),
        static_cast<uint8_t>(ControlCommand::RESUME)
    );
}

TEST_CASE(stream_link_crc_corrupt_trailer_dropped_and_recovers)
{
    TestPair p;

    atl::Vector<uint8_t> ctrl;
    ctrl.push_back(static_cast<uint8_t>(ControlCommand::PAUSE));
    ctrl.push_back(0);
    ctrl.push_back(0);

    atl::Vector<uint8_t> frame = build_frame(WT_CONTROL, ctrl.data(), ctrl.size());
    frame[frame.size() - 1] ^= 0xFF;
    frame[frame.size() - 2] ^= 0xFF;
    p.port_b_raw->inject_raw(frame.data(), frame.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 0U);

    p.port_b_raw->inject_frame(WT_CONTROL, ctrl.data(), ctrl.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
}

// =============================================================================
// Malformed / zero-length frames
// =============================================================================

TEST_CASE(stream_link_zero_length_typed_frames_dropped)
{
    const uint8_t typed[] = {WT_CONTROL, WT_DATA, WT_SET_PARAM, WT_TAP, WT_NODE_INFO};

    for (uint8_t type : typed) {
        TestPair p;
        p.port_b_raw->inject_frame(type, nullptr, 0);
        p.link_b.poll();

        ASSERT_EQ(p.host_b.control_msgs.size(), 0U);
        ASSERT_EQ(p.host_b.data_msgs.size(), 0U);
        ASSERT_EQ(p.host_b.set_param_msgs.size(), 0U);
        ASSERT_EQ(p.host_b.tap_msgs.size(), 0U);
        ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 0U);

        atl::Vector<uint8_t> ctrl;
        ctrl.push_back(static_cast<uint8_t>(ControlCommand::STOP));
        ctrl.push_back(0);
        ctrl.push_back(0);
        p.port_b_raw->inject_frame(WT_CONTROL, ctrl.data(), ctrl.size());
        p.link_b.poll();
        ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    }
}

TEST_CASE(stream_link_truncated_payload_dropped)
{
    TestPair p;

    atl::Vector<uint8_t> sp;
    sp.push_back(HOST_B);
    sp.push_back(0);
    pu16(sp, 1);
    sp.push_back(0);
    sp.push_back(0);
    pu16(sp, 100); // name_len = 100 but no bytes follow

    p.port_b_raw->inject_frame(WT_SET_PARAM, sp.data(), sp.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.set_param_msgs.size(), 0U);
}

TEST_CASE(stream_link_oversized_node_count_dropped)
{
    TestPair p;

    atl::Vector<uint8_t> ni;
    ni.push_back(HOST_A);
    ni.push_back(1);
    pu16(ni, 0xFFFF);

    p.port_b_raw->inject_frame(WT_NODE_INFO, ni.data(), ni.size());
    p.link_b.poll();

    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 0U);

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 1;
    NodeInfo node{};
    node.node_id = 5;
    node.node_name = atl::String("n");
    msg.nodes.push_back(atl::move(node));
    p.link_a.send(msg);
    p.link_b.poll();
    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 1U);
}

// =============================================================================
// Data OOB (total_size vs data_len)
// =============================================================================

TEST_CASE(stream_link_data_total_size_oob_dropped)
{
    TestPair p;

    uint8_t bytes[4] = {1, 2, 3, 4};
    atl::Vector<uint8_t> payload =
        build_data_payload(HOST_A, HOST_B, HOST_B, 0, 0, 4, 4, 1, 0, 4, bytes);

    p.port_b_raw->inject_frame(WT_DATA, payload.data(), payload.size());
    p.link_b.poll();

    ASSERT_EQ(p.host_b.data_msgs.size(), 0U);

    uint8_t good[16];
    for (uint8_t i = 0; i < 16; i++) {
        good[i] = i;
    }
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 4, .element_size = 4, .channels_count = 1};
    msg.data = good;
    p.link_a.send(msg);
    p.link_b.poll();
    ASSERT_EQ(p.host_b.data_msgs.size(), 1U);
}

// =============================================================================
// Large strings (u16 length prefixes)
// =============================================================================

TEST_CASE(stream_link_set_param_large_strings_roundtrip)
{
    TestPair p;

    atl::String name;
    for (int i = 0; i < 300; i++) {
        name.push_back(static_cast<char>('a' + (i % 26)));
    }
    atl::String value;
    for (int i = 0; i < 400; i++) {
        value.push_back(static_cast<char>('A' + (i % 26)));
    }

    SetParamMessage msg{};
    msg.dest_host = HOST_B;
    msg.chain_id = 1;
    msg.node_id = 9;
    msg.param.name = name;
    msg.param.value = value;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.set_param_msgs.size(), 1U);
    const auto& rx = p.host_b.set_param_msgs[0];
    ASSERT_EQ(rx.param.name.size(), 300U);
    ASSERT_EQ(rx.param.value.size(), 400U);
    ASSERT_EQ(memcmp(rx.param.name.c_str(), name.c_str(), 300), 0);
    ASSERT_EQ(memcmp(rx.param.value.c_str(), value.c_str(), 400), 0);
}

TEST_CASE(stream_link_node_info_large_strings_roundtrip)
{
    TestPair p;

    atl::String node_name;
    for (int i = 0; i < 512; i++) {
        node_name.push_back(static_cast<char>('a' + (i % 26)));
    }

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 1;
    NodeInfo node{};
    node.node_id = 3;
    node.node_name = node_name;
    msg.nodes.push_back(atl::move(node));

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 1U);
    const auto& rx = p.pipeline_b.node_info_msgs[0];
    ASSERT_EQ(rx.nodes.size(), 1U);
    ASSERT_EQ(rx.nodes[0].node_name.size(), 512U);
    ASSERT_EQ(memcmp(rx.nodes[0].node_name.c_str(), node_name.c_str(), 512), 0);
}

// =============================================================================
// Re-entrancy (send from inside on_data_message)
// =============================================================================

namespace {

struct ReentrantListener final : public HostMessageHandler
{
    StreamLink* link = nullptr;
    HostId peer_host = 0;
    mutable int data_count = 0;

    void on_control_message(const ControlMessage&) const override {}

    void on_data_message(const DataMessage& msg) const override
    {
        data_count++;
        if (msg.data != nullptr && link != nullptr) {
            DataMessage cfg{};
            cfg.source_host = msg.dest_host;
            cfg.dest_host = peer_host;
            cfg.dest_segment = msg.dest_segment;
            cfg.buffer_config = msg.buffer_config;
            cfg.data = nullptr;
            link->send(cfg);
        }
    }

    void on_set_param_message(const SetParamMessage&) const override {}

    void on_tap_message(const TapMessage&) const override {}
};

} // namespace

TEST_CASE(stream_link_reentrant_send_from_callback)
{
    TestPair p;

    ReentrantListener rl;
    rl.link = &p.link_b;
    rl.peer_host = HOST_A;
    p.link_b.set_listener(&rl, &p.pipeline_b);

    uint8_t payload[8];
    for (uint8_t i = 0; i < 8; i++) {
        payload[i] = static_cast<uint8_t>(i + 1);
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(rl.data_count, 1);
    ASSERT_EQ(p.host_a.data_msgs.size(), 0U);

    p.link_a.poll();
    ASSERT_GE(p.host_a.data_msgs.size(), 1U);
    ASSERT_NULL(p.host_a.data_msgs[0].data);
}

// =============================================================================
// Third-host forwarding
// =============================================================================

TEST_CASE(stream_link_control_third_host_forwarded)
{
    TestPair p;
    constexpr HostId THIRD = 99;

    ControlMessage msg{};
    msg.command = ControlCommand::START;
    msg.dest_host = atl::Some(THIRD);
    msg.chain_id = atl::None;

    ASSERT_TRUE(p.link_a.send(msg));
    p.link_b.poll();

    ASSERT_EQ(p.host_b.control_msgs.size(), 1U);
    ASSERT_EQ(p.host_b.control_msgs[0].dest_host.get_unsafe(), THIRD);
}

TEST_CASE(stream_link_set_param_third_host_forwarded)
{
    TestPair p;
    constexpr HostId THIRD = 99;

    SetParamMessage msg{};
    msg.dest_host = THIRD;
    msg.chain_id = 0;
    msg.node_id = 1;
    msg.param.name = atl::String("x");
    msg.param.value = atl::String("y");

    ASSERT_TRUE(p.link_a.send(msg));
    p.link_b.poll();

    ASSERT_EQ(p.host_b.set_param_msgs.size(), 1U);
    ASSERT_EQ(p.host_b.set_param_msgs[0].dest_host, THIRD);
}

TEST_CASE(stream_link_tap_third_host_forwarded)
{
    TestPair p;
    constexpr HostId THIRD = 99;

    TapMessage msg{};
    msg.dest_host = THIRD;
    msg.tapped_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.tap = atl::None;

    ASSERT_TRUE(p.link_a.send(msg));
    p.link_b.poll();

    ASSERT_EQ(p.host_b.tap_msgs.size(), 1U);
    ASSERT_EQ(p.host_b.tap_msgs[0].dest_host, THIRD);
}

// =============================================================================
// Broadcast with no peer
// =============================================================================

TEST_CASE(uart_link_broadcast_no_peer_returns_true)
{
    auto* port = new FakeStreamPort();
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);

    HostId hosts[] = {HOST_A};
    link.connect({hosts, 1});

    RecordingHostHandler host_handler;
    RecordingPipelineHandler pipeline_handler;
    link.set_listener(&host_handler, &pipeline_handler);

    ControlMessage msg{};
    msg.command = ControlCommand::STOP;
    msg.dest_host = atl::None;
    msg.chain_id = atl::None;

    ASSERT_TRUE(link.send(msg));
    ASSERT_EQ(host_handler.control_msgs.size(), 1U);
}

// =============================================================================
// NodeInfo routing (no duplicate delivery)
// =============================================================================

TEST_CASE(stream_link_node_info_no_duplicate_delivery)
{
    TestPair p;

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 1;
    NodeInfo node{};
    node.node_id = 1;
    node.node_name = atl::String("x");
    msg.nodes.push_back(atl::move(node));

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.pipeline_a.node_info_msgs.size(), 0U);
    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 1U);
}

// =============================================================================
// Credit robustness (cumulative-ack recovery)
// =============================================================================

TEST_CASE(stream_link_credit_cumulative_ack_recovery)
{
    auto* port_a = new FakeStreamPort();
    auto* port_b = new FakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);
    link_a.set_flow_window(2);

    HostId hosts[] = {HOST_A, HOST_B};
    link_a.connect({hosts, 2});
    link_b.connect({hosts, 2});

    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_b;
    link_b.set_listener(&host_b, &pipeline_b);

    constexpr int N = 10;
    uint8_t payload[8];
    for (uint8_t i = 0; i < 8; i++) {
        payload[i] = i;
    }

    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};

    for (int i = 0; i < N; i++) {
        msg.data = payload;
        ASSERT_TRUE(link_a.send(msg));
        link_b.poll();
        link_a.poll();
    }

    ASSERT_EQ(host_b.data_msgs.size(), static_cast<size_t>(N));
}

// =============================================================================
// Livelock bound (no credit -> send returns false)
// =============================================================================

TEST_CASE(stream_link_credit_wait_bounded_without_progress)
{
    auto* port_a = new FakeStreamPort();
    auto* port_b = new FakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);
    link_a.set_flow_window(1);

    HostId hosts[] = {HOST_A, HOST_B};
    link_a.connect({hosts, 2});
    link_b.connect({hosts, 2});
    link_a.set_handshake_timeout(5);

    uint8_t payload[8] = {0};
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    ASSERT_TRUE(link_a.send(msg));
    ASSERT_FALSE(link_a.send(msg));
}

// =============================================================================
// Peer-close via is_connected()
// =============================================================================

TEST_CASE(stream_link_credit_wait_bails_on_disconnect)
{
    auto* port_a = new FakeStreamPort();
    auto* port_b = new FakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);
    link_a.set_flow_window(1);

    HostId hosts[] = {HOST_A, HOST_B};
    link_a.connect({hosts, 2});
    link_b.connect({hosts, 2});
    link_a.set_handshake_timeout(5000);

    uint8_t payload[8] = {0};
    DataMessage msg{};
    msg.source_host = HOST_A;
    msg.dest_host = HOST_B;
    msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
    msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};
    msg.data = payload;

    ASSERT_TRUE(link_a.send(msg));
    port_a->set_connected(false);
    ASSERT_FALSE(link_a.send(msg));
}

TEST_CASE(stream_link_handshake_bails_on_disconnect)
{
    auto* port = new FakeStreamPort();
    port->set_connected(false);
    StreamLink link(HOST_A, atl::UniquePtr<StreamPort>(port), HOST_A);
    link.set_handshake_timeout(5000);

    const HostId peers[] = {HOST_B};
    ASSERT_FALSE(link.connect({peers, 1}));
}

// =============================================================================
// Serializer round-trips (empty strings, empty node list)
// =============================================================================

TEST_CASE(stream_link_set_param_empty_strings_roundtrip)
{
    TestPair p;

    SetParamMessage msg{};
    msg.dest_host = HOST_B;
    msg.chain_id = 0;
    msg.node_id = 0;
    msg.param.name = atl::String("");
    msg.param.value = atl::String("");
    msg.param.channel = atl::None;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.host_b.set_param_msgs.size(), 1U);
    const auto& rx = p.host_b.set_param_msgs[0];
    ASSERT_EQ(rx.param.name.size(), 0U);
    ASSERT_EQ(rx.param.value.size(), 0U);
    ASSERT_TRUE(rx.param.channel.is_none());
}

TEST_CASE(stream_link_node_info_empty_list_roundtrip)
{
    TestPair p;

    NodeInfoMessage msg{};
    msg.source_host = HOST_A;
    msg.chain_id = 7;

    p.link_a.send(msg);
    p.link_b.poll();

    ASSERT_EQ(p.pipeline_b.node_info_msgs.size(), 1U);
    const auto& rx = p.pipeline_b.node_info_msgs[0];
    ASSERT_EQ(rx.source_host, HOST_A);
    ASSERT_EQ(rx.chain_id, 7);
    ASSERT_EQ(rx.nodes.size(), 0U);
}

// =============================================================================
// Frame codec: MAX_FRAME_LEN rejection
// =============================================================================

TEST_CASE(frame_codec_rejects_oversized_frame_and_recovers)
{
    struct Recorder : FrameCodec::Listener
    {
        int count = 0;
        uint8_t last_type = 0;

        void on_frame(uint8_t type, const uint8_t*, size_t) override
        {
            last_type = type;
            count++;
        }
    };

    Recorder rec;
    FrameCodec codec(&rec);

    // Craft a raw header with length > MAX_FRAME_LEN
    uint8_t bad_header[] = {
        0xA5,
        0x5A, // SYNC
        0x02,
        0x00,
        0x01,
        0x00, // LEN = 65538 (> 65536)
        0x01 // TYPE
    };
    codec.feed(bad_header, sizeof(bad_header));
    ASSERT_EQ(rec.count, 0);

    // Now feed a valid frame — codec should have returned to HuntSync
    uint8_t payload[] = {0xAA, 0xBB};
    uint8_t buf[16];
    size_t frame_len = codec.build_frame(0x42, payload, 2, buf);
    codec.feed(buf, frame_len);

    ASSERT_EQ(rec.count, 1);
    ASSERT_EQ(rec.last_type, 0x42);
}

// =============================================================================
// Concurrency: multi-threaded sends with ThreadPerTaskExecutor pattern
// =============================================================================

TEST_CASE(stream_link_concurrent_sends_no_corruption)
{
    auto* port_a = new LockedFakeStreamPort();
    auto* port_b = new LockedFakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);

    link_a.set_flow_window(1000);
    link_a.set_handshake_timeout(5000);
    link_b.set_handshake_timeout(5000);
    link_a.set_drain_duration(0);
    link_b.set_drain_duration(0);

    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    auto handle_b = Thread::spawn([&]() { return link_b.connect({peers_b, 1}); });
    ASSERT_TRUE(link_a.connect({peers_a, 1}));
    ASSERT_TRUE(handle_b.join().get_or(false));

    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_b;
    link_b.set_listener(&host_b, &pipeline_b);

    constexpr int NUM_THREADS = 4;
    constexpr int MSGS_PER_THREAD = 50;
    constexpr int TOTAL = NUM_THREADS * MSGS_PER_THREAD;

    // Polls until every message has arrived; only this thread touches host_b
    auto poller = Thread::spawn([&]() {
        const uint64_t deadline = ::testing::monotonic_ms() + 5000;
        while (host_b.data_msgs.size() < static_cast<size_t>(TOTAL)
               && ::testing::monotonic_ms() < deadline) {
            link_b.poll();
            Thread::sleep_ms(1);
        }
        link_b.poll();
        return true;
    });

    atl::Vector<JoinHandle<bool>> senders;
    for (int t = 0; t < NUM_THREADS; t++) {
        senders.push_back(Thread::spawn([&, t]() {
            uint8_t payload[16];
            for (uint8_t i = 0; i < 16; i++) {
                payload[i] = static_cast<uint8_t>(t * 16 + i);
            }

            DataMessage msg{};
            msg.source_host = HOST_A;
            msg.dest_host = HOST_B;
            msg.dest_segment = {.host = HOST_B, .chain = 0, .occurrence = 0};
            msg.buffer_config = {.elements_per_channel = 4, .element_size = 4, .channels_count = 1};
            msg.data = payload;

            for (int i = 0; i < MSGS_PER_THREAD; i++) {
                ASSERT_TRUE(link_a.send(msg));
            }
            return true;
        }));
    }

    for (auto& h : senders) {
        ASSERT_TRUE(h.join().get_or(false));
    }
    ASSERT_TRUE(poller.join().get_or(false));

    ASSERT_EQ(host_b.data_msgs.size(), static_cast<size_t>(TOTAL));
}

// =============================================================================
// Concurrency: ThreadPerTaskExecutor-style concurrent segment sends + poll
// =============================================================================

TEST_CASE(stream_link_thread_per_task_executor_pattern)
{
    auto* port_a = new LockedFakeStreamPort();
    auto* port_b = new LockedFakeStreamPort();
    port_a->set_peer(port_b);
    port_b->set_peer(port_a);

    StreamLink link_a(HOST_A, atl::UniquePtr<StreamPort>(port_a), HOST_A);
    StreamLink link_b(HOST_B, atl::UniquePtr<StreamPort>(port_b), HOST_A);

    link_a.set_flow_window(100);
    link_a.set_handshake_timeout(5000);
    link_b.set_handshake_timeout(5000);
    link_a.set_drain_duration(0);
    link_b.set_drain_duration(0);

    const HostId peers_a[] = {HOST_B};
    const HostId peers_b[] = {HOST_A};
    auto handle_b = Thread::spawn([&]() { return link_b.connect({peers_b, 1}); });
    ASSERT_TRUE(link_a.connect({peers_a, 1}));
    ASSERT_TRUE(handle_b.join().get_or(false));

    RecordingHostHandler host_b;
    RecordingPipelineHandler pipeline_b;
    link_b.set_listener(&host_b, &pipeline_b);

    constexpr int NUM_SEGMENTS = 3;
    constexpr int POLLS_PER_SEGMENT = 20;
    constexpr int TOTAL = NUM_SEGMENTS * POLLS_PER_SEGMENT;

    ThreadPerTaskExecutor executor({.poll_interval_us = 100});

    // Polls until every message has arrived; only this thread touches host_b
    auto poll_handle = Thread::spawn([&]() {
        const uint64_t deadline = ::testing::monotonic_ms() + 5000;
        while (host_b.data_msgs.size() < static_cast<size_t>(TOTAL)
               && ::testing::monotonic_ms() < deadline) {
            link_b.poll();
            Thread::sleep_ms(1);
        }
        link_b.poll();
        return true;
    });

    // Simulate segment threads: each submits a polling task that sends data
    atl::Array<Atomic<int>, NUM_SEGMENTS> counters{};
    atl::Vector<TaskExecutor::TaskId> task_ids;
    for (int seg = 0; seg < NUM_SEGMENTS; seg++) {
        Atomic<int>* counter = &counters[static_cast<size_t>(seg)];
        auto task = executor.submit([&link_a, counter, seg]() {
            if (counter->load(MemoryOrder::Relaxed) >= POLLS_PER_SEGMENT) {
                return;
            }

            uint8_t payload[8];
            for (uint8_t i = 0; i < 8; i++) {
                payload[i] = static_cast<uint8_t>(seg * 8 + i);
            }

            DataMessage msg{};
            msg.source_host = HOST_A;
            msg.dest_host = HOST_B;
            msg.dest_segment = {
                .host = HOST_B, .chain = static_cast<uint8_t>(seg), .occurrence = 0
            };
            msg.buffer_config = {.elements_per_channel = 2, .element_size = 4, .channels_count = 1};
            msg.data = payload;

            link_a.send(msg);
            counter->fetch_add(1, MemoryOrder::Relaxed);
        });
        task_ids.push_back(task.id);
    }

    bool all_done = false;
    for (int waited_ms = 0; waited_ms < 5000 && !all_done; ++waited_ms) {
        all_done = true;
        for (const auto& counter : counters) {
            all_done = all_done && counter.load(MemoryOrder::Relaxed) >= POLLS_PER_SEGMENT;
        }
        if (!all_done) {
            Thread::sleep_ms(1);
        }
    }
    for (auto id : task_ids) {
        executor.stop(id);
    }
    ASSERT_TRUE(all_done);
    ASSERT_TRUE(poll_handle.join().get_or(false));

    ASSERT_EQ(host_b.data_msgs.size(), static_cast<size_t>(TOTAL));
}
