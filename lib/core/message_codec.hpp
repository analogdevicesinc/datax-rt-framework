/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/option.hpp"
#include "core/link_messages.hpp"

namespace ADI::dxrt {

class HostMessageHandler;
class PipelineMessageHandler;

/// Byte encoding of the link messages, for links that carry them through memory or a wire.
///
/// Little-endian, no padding; a DataMessage carries its block inline. The type travels
/// separately (in the link's own frame or packet header), so links can add their own types
/// from FIRST_LINK_TYPE up.
namespace message_codec {

    enum class MessageType : uint8_t
    {
        Control = 0,
        Data = 1,
        SetParam = 2,
        Tap = 3,
        NodeInfo = 4
    };

    inline constexpr uint8_t FIRST_LINK_TYPE = 5;

    constexpr MessageType type_of(const ControlMessage& /*msg*/)
    {
        return MessageType::Control;
    }

    constexpr MessageType type_of(const DataMessage& /*msg*/)
    {
        return MessageType::Data;
    }

    constexpr MessageType type_of(const SetParamMessage& /*msg*/)
    {
        return MessageType::SetParam;
    }

    constexpr MessageType type_of(const TapMessage& /*msg*/)
    {
        return MessageType::Tap;
    }

    constexpr MessageType type_of(const NodeInfoMessage& /*msg*/)
    {
        return MessageType::NodeInfo;
    }

    /// Bytes serialize() may write for `msg`
    size_t max_size(const ControlMessage& msg);
    size_t max_size(const DataMessage& msg);
    size_t max_size(const SetParamMessage& msg);
    size_t max_size(const TapMessage& msg);
    size_t max_size(const NodeInfoMessage& msg);

    /// Writes `msg` to `dst`, which holds at least max_size(msg) bytes; returns the bytes written
    size_t serialize(const ControlMessage& msg, uint8_t* dst);
    size_t serialize(const DataMessage& msg, uint8_t* dst);
    size_t serialize(const SetParamMessage& msg, uint8_t* dst);
    size_t serialize(const TapMessage& msg, uint8_t* dst);
    size_t serialize(const NodeInfoMessage& msg, uint8_t* dst);

    /// None if the payload is truncated or inconsistent
    atl::Option<SetParamMessage> deserialize_set_param(const uint8_t* payload, size_t len);
    atl::Option<NodeInfoMessage> deserialize_node_info(const uint8_t* payload, size_t len);

    enum class Dispatched : uint8_t
    {
        Dropped, // unknown type or malformed payload, logged
        Message,
        Block, // a DataMessage that carried a data block
    };

    /// Decodes a payload of `type` and hands it to the listener it is for (if not null)
    Dispatched dispatch(
        uint8_t type,
        const uint8_t* payload,
        size_t len,
        const HostMessageHandler* host,
        const PipelineMessageHandler* pipeline
    );

} // namespace message_codec

} // namespace ADI::dxrt
