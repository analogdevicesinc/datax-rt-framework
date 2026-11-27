/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/message_codec.hpp"

#include <string.h>

#include "core/logging.hpp"
#include "core/message_link.hpp"

DXRT_LOG_MODULE_REGISTER(message_codec, DXRT_LOG_LEVEL);

namespace ADI::dxrt::message_codec {

namespace {

    // Serialized field sizes
    constexpr size_t CHAIN_SEGMENT_ID_SIZE = 4; // host(1) + chain(1) + occurrence(2)
    constexpr size_t BUFFER_CONFIG_SIZE =
        14; // elements(4) + element_size(4) + channels(4) + layout(1) + is_floating_point(1)
    constexpr size_t TAP_CONFIG_SIZE = 2 + CHAIN_SEGMENT_ID_SIZE; // node_id(2) + segment

    constexpr size_t CONTROL_MAX_SIZE =
        1 + 1 + 1 + 1 + 1; // command + has_dest + dest + has_chain + chain
    constexpr size_t DATA_HEADER_SIZE = 1 + 1 + CHAIN_SEGMENT_ID_SIZE + BUFFER_CONFIG_SIZE + 4;
    constexpr size_t SET_PARAM_FIXED_SIZE =
        1 + 1 + 2 + 1 + 1; // dest + chain + node_id + has_channel + channel
    constexpr size_t TAP_MAX_SIZE = 1 + CHAIN_SEGMENT_ID_SIZE + 1 + TAP_CONFIG_SIZE;
    constexpr size_t NODE_INFO_HEADER_SIZE = 1 + 1 + 2; // source + chain + node_count

    void put_u16_le(uint8_t* dst, uint16_t val)
    {
        dst[0] = static_cast<uint8_t>(val);
        dst[1] = static_cast<uint8_t>(val >> 8);
    }

    void put_u32_le(uint8_t* dst, uint32_t val)
    {
        dst[0] = static_cast<uint8_t>(val);
        dst[1] = static_cast<uint8_t>(val >> 8);
        dst[2] = static_cast<uint8_t>(val >> 16);
        dst[3] = static_cast<uint8_t>(val >> 24);
    }

    uint16_t get_u16_le(const uint8_t* src)
    {
        return static_cast<uint16_t>(
            static_cast<uint16_t>(src[0])
            | static_cast<uint16_t>(static_cast<uint16_t>(src[1]) << 8)
        );
    }

    uint32_t get_u32_le(const uint8_t* src)
    {
        return static_cast<uint32_t>(src[0]) | (static_cast<uint32_t>(src[1]) << 8)
            | (static_cast<uint32_t>(src[2]) << 16) | (static_cast<uint32_t>(src[3]) << 24);
    }

    // Bounds-checked reader for deserialization
    struct Reader
    {
        const uint8_t* p;
        size_t len;
        size_t off = 0;
        bool bad = false;

        bool need(size_t n)
        {
            if (bad || n > len || off > len - n) {
                bad = true;
                return false;
            }
            return true;
        }

        uint8_t u8()
        {
            if (!need(1)) {
                return 0;
            }
            return p[off++];
        }

        uint16_t u16()
        {
            if (!need(2)) {
                return 0;
            }
            uint16_t v = get_u16_le(p + off);
            off += sizeof(uint16_t);
            return v;
        }

        uint32_t u32()
        {
            if (!need(4)) {
                return 0;
            }
            uint32_t v = get_u32_le(p + off);
            off += sizeof(uint32_t);
            return v;
        }

        atl::String read_string(size_t n)
        {
            if (!need(n)) {
                return atl::String{};
            }
            atl::String s(reinterpret_cast<const char*>(p + off), n);
            off += n;
            return s;
        }

        [[nodiscard]] bool failed() const { return bad; }
    };

    ChainSegmentId deserialize_chain_segment_id(Reader& r)
    {
        return ChainSegmentId{.host = r.u8(), .chain = r.u8(), .occurrence = r.u16()};
    }

    BufferConfig deserialize_buffer_config(Reader& r)
    {
        return BufferConfig{
            .elements_per_channel = r.u32(),
            .element_size = r.u32(),
            .channels_count = r.u32(),
            .layout = static_cast<BufferLayout>(r.u8()),
            .is_floating_point = static_cast<bool>(r.u8()),
        };
    }

    TapConfig deserialize_tap_config(Reader& r)
    {
        return TapConfig{.node_id = r.u16(), .segment = deserialize_chain_segment_id(r)};
    }

    atl::Option<ControlMessage> deserialize_control(const uint8_t* payload, size_t len)
    {
        Reader r{.p = payload, .len = len};
        ControlMessage msg{};

        msg.command = static_cast<ControlCommand>(r.u8());
        if (r.u8() != 0) {
            msg.dest_host = atl::Some(HostId{r.u8()});
        }
        if (r.u8() != 0) {
            msg.chain_id = atl::Some(ChainId{r.u8()});
        }

        if (r.failed()) {
            return atl::None;
        }
        return atl::Some(msg);
    }

    // `data` points into `payload`
    atl::Option<DataMessage> deserialize_data(const uint8_t* payload, size_t len)
    {
        Reader r{.p = payload, .len = len};
        DataMessage msg{
            .source_host = r.u8(),
            .dest_host = r.u8(),
            .dest_segment = deserialize_chain_segment_id(r),
            .buffer_config = deserialize_buffer_config(r),
            .data = nullptr,
        };

        uint32_t data_len = r.u32();

        if (r.failed()) {
            return atl::None;
        }

        if (data_len > 0) {
            if (data_len != msg.buffer_config.total_size() || !r.need(data_len)) {
                return atl::None;
            }
            msg.data = const_cast<uint8_t*>(payload + r.off);
        }

        return atl::Some(msg);
    }

    atl::Option<TapMessage> deserialize_tap(const uint8_t* payload, size_t len)
    {
        Reader r{.p = payload, .len = len};
        TapMessage msg{};

        msg.dest_host = r.u8();
        msg.tapped_segment = deserialize_chain_segment_id(r);
        if (r.u8() != 0) {
            msg.tap = atl::Some(deserialize_tap_config(r));
        }

        if (r.failed()) {
            return atl::None;
        }
        return atl::Some(msg);
    }

} // namespace

// =============================================================================
// Sizes
// =============================================================================

size_t max_size(const ControlMessage& /*msg*/)
{
    return CONTROL_MAX_SIZE;
}

size_t max_size(const DataMessage& msg)
{
    return DATA_HEADER_SIZE + ((msg.data != nullptr) ? msg.buffer_config.total_size() : 0);
}

size_t max_size(const SetParamMessage& msg)
{
    return SET_PARAM_FIXED_SIZE + 2 + msg.param.name.size() + 2 + msg.param.value.size();
}

size_t max_size(const TapMessage& /*msg*/)
{
    return TAP_MAX_SIZE;
}

size_t max_size(const NodeInfoMessage& msg)
{
    size_t size = NODE_INFO_HEADER_SIZE;
    for (const auto& node : msg.nodes) {
        size += 2 + 2 + node.node_name.size();
        size += 2;
        for (const auto& param : node.params) {
            size += 2 + param.name.size();
            size += 2;
            for (const auto& value : param.values) {
                size += 2 + value.size();
            }
        }
    }
    return size;
}

// =============================================================================
// Serializers
// =============================================================================

size_t serialize(const ControlMessage& msg, uint8_t* dst)
{
    size_t off = 0;
    dst[off++] = static_cast<uint8_t>(msg.command);
    dst[off++] = msg.dest_host.is_some() ? 1 : 0;
    if (msg.dest_host.is_some()) {
        dst[off++] = msg.dest_host.get_unsafe();
    }
    dst[off++] = msg.chain_id.is_some() ? 1 : 0;
    if (msg.chain_id.is_some()) {
        dst[off++] = msg.chain_id.get_unsafe();
    }
    return off;
}

size_t serialize(const DataMessage& msg, uint8_t* dst)
{
    size_t off = 0;
    dst[off++] = msg.source_host;
    dst[off++] = msg.dest_host;

    // ChainSegmentId
    dst[off++] = msg.dest_segment.host;
    dst[off++] = msg.dest_segment.chain;
    put_u16_le(dst + off, msg.dest_segment.occurrence);
    off += 2;

    // BufferConfig
    put_u32_le(dst + off, msg.buffer_config.elements_per_channel);
    off += 4;
    put_u32_le(dst + off, msg.buffer_config.element_size);
    off += 4;
    put_u32_le(dst + off, msg.buffer_config.channels_count);
    off += 4;
    dst[off++] = static_cast<uint8_t>(msg.buffer_config.layout);
    dst[off++] = static_cast<uint8_t>(msg.buffer_config.is_floating_point);

    if (msg.data != nullptr) {
        uint32_t data_len = msg.buffer_config.total_size();
        put_u32_le(dst + off, data_len);
        off += 4;
        memcpy(dst + off, msg.data, data_len);
        off += data_len;
    } else {
        put_u32_le(dst + off, 0);
        off += 4;
    }

    return off;
}

size_t serialize(const SetParamMessage& msg, uint8_t* dst)
{
    size_t off = 0;
    dst[off++] = msg.dest_host;
    dst[off++] = msg.chain_id;
    put_u16_le(dst + off, msg.node_id);
    off += 2;
    dst[off++] = msg.param.channel.is_some() ? 1 : 0;
    dst[off++] = msg.param.channel.get_or(0);
    put_u16_le(dst + off, static_cast<uint16_t>(msg.param.name.size()));
    off += 2;
    memcpy(dst + off, msg.param.name.c_str(), msg.param.name.size());
    off += msg.param.name.size();
    put_u16_le(dst + off, static_cast<uint16_t>(msg.param.value.size()));
    off += 2;
    memcpy(dst + off, msg.param.value.c_str(), msg.param.value.size());
    off += msg.param.value.size();
    return off;
}

size_t serialize(const TapMessage& msg, uint8_t* dst)
{
    size_t off = 0;
    dst[off++] = msg.dest_host;

    // tapped_segment
    dst[off++] = msg.tapped_segment.host;
    dst[off++] = msg.tapped_segment.chain;
    put_u16_le(dst + off, msg.tapped_segment.occurrence);
    off += 2;

    dst[off++] = msg.tap.is_some() ? 1 : 0;
    if (msg.tap.is_some()) {
        const auto& cfg = msg.tap.get_unsafe();
        put_u16_le(dst + off, cfg.node_id);
        off += 2;
        dst[off++] = cfg.segment.host;
        dst[off++] = cfg.segment.chain;
        put_u16_le(dst + off, cfg.segment.occurrence);
        off += 2;
    }
    return off;
}

size_t serialize(const NodeInfoMessage& msg, uint8_t* dst)
{
    size_t off = 0;
    dst[off++] = msg.source_host;
    dst[off++] = msg.chain_id;
    put_u16_le(dst + off, static_cast<uint16_t>(msg.nodes.size()));
    off += 2;

    for (const auto& node : msg.nodes) {
        put_u16_le(dst + off, node.node_id);
        off += 2;
        put_u16_le(dst + off, static_cast<uint16_t>(node.node_name.size()));
        off += 2;
        memcpy(dst + off, node.node_name.c_str(), node.node_name.size());
        off += node.node_name.size();

        put_u16_le(dst + off, static_cast<uint16_t>(node.params.size()));
        off += 2;
        for (const auto& param : node.params) {
            put_u16_le(dst + off, static_cast<uint16_t>(param.name.size()));
            off += 2;
            memcpy(dst + off, param.name.c_str(), param.name.size());
            off += param.name.size();

            put_u16_le(dst + off, static_cast<uint16_t>(param.values.size()));
            off += 2;
            for (const auto& value : param.values) {
                put_u16_le(dst + off, static_cast<uint16_t>(value.size()));
                off += 2;
                memcpy(dst + off, value.c_str(), value.size());
                off += value.size();
            }
        }
    }

    return off;
}

// =============================================================================
// Deserializers
// =============================================================================

atl::Option<SetParamMessage> deserialize_set_param(const uint8_t* payload, size_t len)
{
    Reader r{.p = payload, .len = len};
    SetParamMessage msg{};

    msg.dest_host = r.u8();
    msg.chain_id = r.u8();
    msg.node_id = r.u16();
    uint8_t has_channel = r.u8();
    ChannelIndex channel_val = r.u8();
    if (has_channel) {
        msg.param.channel = atl::Some(channel_val);
    }
    msg.param.name = r.read_string(r.u16());
    msg.param.value = r.read_string(r.u16());

    if (r.failed()) {
        return atl::None;
    }
    return atl::Some(atl::move(msg));
}

atl::Option<NodeInfoMessage> deserialize_node_info(const uint8_t* payload, size_t len)
{
    Reader r{.p = payload, .len = len};
    NodeInfoMessage msg{};

    msg.source_host = r.u8();
    msg.chain_id = r.u8();
    uint16_t node_count = r.u16();
    if (r.failed()) {
        return atl::None;
    }

    for (uint16_t i = 0; i < node_count; i++) {
        NodeInfo node{};
        node.node_id = r.u16();
        uint16_t name_len = r.u16();
        node.node_name = r.read_string(name_len);

        uint16_t param_count = r.u16();
        if (r.failed()) {
            return atl::None;
        }
        for (uint16_t j = 0; j < param_count; j++) {
            ParamInfo param{};
            uint16_t param_name_len = r.u16();
            param.name = r.read_string(param_name_len);

            uint16_t value_count = r.u16();
            if (r.failed()) {
                return atl::None;
            }
            for (uint16_t k = 0; k < value_count; k++) {
                uint16_t value_len = r.u16();
                param.values.push_back(r.read_string(value_len));
                if (r.failed()) {
                    return atl::None;
                }
            }
            node.params.push_back(atl::move(param));
        }
        msg.nodes.push_back(atl::move(node));
    }

    return atl::Some(atl::move(msg));
}

// =============================================================================
// Dispatch
// =============================================================================

Dispatched dispatch(
    uint8_t type,
    const uint8_t* payload,
    size_t len,
    const HostMessageHandler* host,
    const PipelineMessageHandler* pipeline
)
{
    switch (static_cast<MessageType>(type)) {
        case MessageType::Control: {
            atl::Option<ControlMessage> parsed = deserialize_control(payload, len);
            if (parsed.is_none()) {
                DXRT_LOG_WRN("Dropping malformed Control message");
                return Dispatched::Dropped;
            }
            if (host) {
                host->on_control_message(parsed.get_unsafe());
            }
            return Dispatched::Message;
        }
        case MessageType::Data: {
            atl::Option<DataMessage> parsed = deserialize_data(payload, len);
            if (parsed.is_none()) {
                DXRT_LOG_WRN("Dropping malformed Data message");
                return Dispatched::Dropped;
            }
            const DataMessage& dm = parsed.get_unsafe();
            if (host) {
                host->on_data_message(dm);
            }
            return (dm.data != nullptr) ? Dispatched::Block : Dispatched::Message;
        }
        case MessageType::SetParam: {
            atl::Option<SetParamMessage> parsed = deserialize_set_param(payload, len);
            if (parsed.is_none()) {
                DXRT_LOG_WRN("Dropping malformed SetParam message");
                return Dispatched::Dropped;
            }
            if (host) {
                host->on_set_param_message(parsed.get_unsafe());
            }
            return Dispatched::Message;
        }
        case MessageType::Tap: {
            atl::Option<TapMessage> parsed = deserialize_tap(payload, len);
            if (parsed.is_none()) {
                DXRT_LOG_WRN("Dropping malformed Tap message");
                return Dispatched::Dropped;
            }
            if (host) {
                host->on_tap_message(parsed.get_unsafe());
            }
            return Dispatched::Message;
        }
        case MessageType::NodeInfo: {
            atl::Option<NodeInfoMessage> parsed = deserialize_node_info(payload, len);
            if (parsed.is_none()) {
                DXRT_LOG_WRN("Dropping malformed NodeInfo message");
                return Dispatched::Dropped;
            }
            if (pipeline) {
                pipeline->on_node_info(parsed.get_unsafe());
            }
            return Dispatched::Message;
        }
    }
    DXRT_LOG_WRN("Unknown message type %u", static_cast<unsigned>(type));
    return Dispatched::Dropped;
}

} // namespace ADI::dxrt::message_codec
