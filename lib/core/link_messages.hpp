/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "core/buffer.hpp"
#include "core/pipeline_types.hpp"

namespace ADI::dxrt {

//--------------------------------------------------------------------------
// ControlMessage - Chain lifecycle commands (PipelineManager -> HostRuntime)
//--------------------------------------------------------------------------
enum class ControlCommand : uint8_t
{
    LOAD,
    UNLOAD,
    START,
    STOP,
    PAUSE,
    RESUME
};

struct ControlMessage
{
    ControlCommand command{};
    atl::Option<HostId> dest_host{}; // atl::None = broadcast, atl::Some = specific host
    atl::Option<ChainId> chain_id{}; // atl::None = all chains, atl::Some = specific chain
};

//--------------------------------------------------------------------------
// DataMessage - Buffer data (HostRuntime -> HostRuntime)
//--------------------------------------------------------------------------
struct DataMessage
{
    HostId source_host{};
    HostId dest_host{};
    ChainSegmentId dest_segment{};

    BufferConfig buffer_config{};

    uint8_t* data = nullptr; // nullptr signals config-only message
    Buffer* swap_source = nullptr; // producer output buffer; link may steal/swap
};

//--------------------------------------------------------------------------
// NodeInfoMessage - Node identity and parameters (HostRuntime -> PipelineManager)
//--------------------------------------------------------------------------
struct NodeInfoMessage
{
    HostId source_host{};
    ChainId chain_id{};
    atl::Vector<NodeInfo> nodes{}; // One entry per node in the segment(s)
};

//--------------------------------------------------------------------------
// SetParamMessage - Set a parameter on a specific node (PipelineManager -> HostRuntime)
//--------------------------------------------------------------------------
struct SetParamMessage
{
    HostId dest_host{};
    ChainId chain_id{};
    NodeId node_id{};
    ParameterValue param{};
};

//--------------------------------------------------------------------------
// TapMessage - Set/clear tap on a node (PipelineManager -> HostRuntime)
//--------------------------------------------------------------------------
struct TapMessage
{
    HostId dest_host{};
    ChainSegmentId tapped_segment{};
    atl::Option<TapConfig> tap{}; // atl::None = clear tap
};

} // namespace ADI::dxrt
