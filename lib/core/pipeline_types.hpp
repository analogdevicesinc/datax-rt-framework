/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/atl.hpp"

namespace ADI::dxrt {

//--------------------------------------------------------------------------
// Primitive type aliases
//--------------------------------------------------------------------------

using HostId = uint8_t;
using ChainId = uint8_t;
using NodeId = uint16_t;
using ChannelIndex = uint8_t;

//--------------------------------------------------------------------------
// Enums
//--------------------------------------------------------------------------

/**
 * @brief State of a ChainSegment
 *
 * Shared enum used by ChainSegment and reported to PipelineManager.
 */
enum class SegmentState : uint8_t
{
    LOADED, // Nodes created, waiting for params
    IDLE, // Parameters set, ready to start
    PAUSED, // After start() or pause()
    RUNNING // Actively polling
};

static_assert(
    static_cast<uint8_t>(SegmentState::LOADED) < static_cast<uint8_t>(SegmentState::IDLE)
        && static_cast<uint8_t>(SegmentState::IDLE) < static_cast<uint8_t>(SegmentState::PAUSED)
        && static_cast<uint8_t>(SegmentState::PAUSED) < static_cast<uint8_t>(SegmentState::RUNNING),
    "aggregate >= target convergence logic relies on this ordering"
);

enum class DynamicParameterType : bool
{
    PerNode,
    PerChannel
};

//--------------------------------------------------------------------------
// Small structs
//--------------------------------------------------------------------------

/**
 * @brief Composite segment identifier
 *
 * Embeds uniqueness directly: a host appearing multiple times in the same
 * chain gets distinct segment IDs via the occurrence field.
 */
struct ChainSegmentId
{
    HostId host{};
    ChainId chain{};
    uint16_t occurrence{};

    static constexpr ChainId TAP_CHAIN_ID{0xFF};

    static constexpr ChainSegmentId make_tap(HostId host)
    {
        return {.host = host, .chain = TAP_CHAIN_ID, .occurrence = 0};
    }

    bool operator<(const ChainSegmentId& other) const
    {
        if (chain != other.chain) {
            return chain < other.chain;
        }
        if (host != other.host) {
            return host < other.host;
        }
        return occurrence < other.occurrence;
    }

    bool operator==(const ChainSegmentId& other) const
    {
        return chain == other.chain && host == other.host && occurrence == other.occurrence;
    }
};

struct DynamicParameter
{
    atl::StringView name;
    DynamicParameterType shared = DynamicParameterType::PerNode;
};

struct ParameterValue
{
    atl::String name;
    atl::String value;
    atl::Option<ChannelIndex> channel{};
};

using ParameterValues = atl::Vector<ParameterValue>;

using TopologyEdge = atl::Pair<HostId, HostId>;

/**
 * @brief Configuration for tapping a node's output
 */
struct TapConfig
{
    NodeId node_id{};
    ChainSegmentId segment{};
};

//--------------------------------------------------------------------------
// Node info types (reported from HostRuntime to PipelineManager)
//--------------------------------------------------------------------------

struct ParamInfo
{
    atl::String name{};
    atl::Vector<atl::String> values{}; // size() == 1 for PerNode, == channel_count for PerChannel
};

struct NodeInfo
{
    NodeId node_id{};
    atl::String node_name{};
    atl::Vector<ParamInfo> params{}; // Empty if node has no dynamic parameters
};

} // namespace ADI::dxrt
