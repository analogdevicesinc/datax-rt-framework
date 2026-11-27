/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "core/chain_segment.hpp"
#include "core/host_runtime.hpp"
#include "core/link_messages.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline.hpp"
#include "core/pipeline_manager.hpp"
#include "mock_message_link.hpp"
#include "mock_node.hpp"

namespace ADI::dxrt::testing {

// =============================================================================
// HostMessageHandler Helpers
// =============================================================================
// HostRuntime's on_*_message methods are private (they're virtual overrides
// called through HostMessageHandler* by message links). Tests cast to the base.

inline void send_to(const HostRuntime& hr, const ControlMessage& msg)
{
    static_cast<const HostMessageHandler&>(hr).on_control_message(msg);
}

inline void send_to(const HostRuntime& hr, const DataMessage& msg)
{
    static_cast<const HostMessageHandler&>(hr).on_data_message(msg);
}

inline void send_to(const HostRuntime& hr, const SetParamMessage& msg)
{
    static_cast<const HostMessageHandler&>(hr).on_set_param_message(msg);
}

inline void send_to(const HostRuntime& hr, const TapMessage& msg)
{
    static_cast<const HostMessageHandler&>(hr).on_tap_message(msg);
}

// =============================================================================
// ChainSegment Helpers
// =============================================================================
// Tests own the segments they create, so they poll them directly.

inline void apply_command(ChainSegment& seg, SegmentCommand command)
{
    seg.post(atl::move(command));
    seg.poll();
}

inline void apply_command(ChainSegment& seg, SegmentCommand::Kind kind)
{
    apply_command(seg, SegmentCommand{.kind = kind});
}

// =============================================================================
// Node Creation Helper
// =============================================================================

inline NodeDefinition make_node(NodeId id, HostId host)
{
    NodeDefinition n{};
    n.id = id;
    n.host = host;
    return n;
}

// =============================================================================
// Factory Helpers
// =============================================================================

inline NodeFactory make_test_factory()
{
    NodeFactory f;
    for (NodeId id = 1; id <= 200; ++id) {
        f.add<mocks::MockNode>(id, "MockNode");
    }
    return f;
}

inline NodeFactory make_params_factory()
{
    static constexpr DynamicParameter s_params[] = {
        {.name = "gain", .shared = DynamicParameterType::PerNode},
        {.name = "offset", .shared = DynamicParameterType::PerChannel},
    };
    NodeFactory f;
    for (NodeId id = 1; id <= 200; ++id) {
        f.add<mocks::MockNode>(id, "ParamNode", atl::Span<const DynamicParameter>(s_params, 2));
    }
    return f;
}

// =============================================================================
// Assertion Helpers
// =============================================================================

inline bool was_config_sent_to_host(const mocks::MockMessageLink& link, HostId host)
{
    for (const auto& msg : link.get_sent_data_messages()) {
        if (msg.data == nullptr && msg.dest_host == host) {
            return true;
        }
    }
    return false;
}

// =============================================================================
// Single Host Pipeline Helpers
// =============================================================================

inline Pipeline create_simple_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "SimplePipeline";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";
    chain.nodes.push_back(make_node(10, 0));
    chain.nodes.push_back(make_node(20, 0));

    pipeline.chains.push_back(chain);
    return pipeline;
}

// =============================================================================
// Two Host Pipeline Helpers
// =============================================================================

inline Pipeline create_two_host_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "TwoHostPipeline";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";
    chain.nodes.push_back(make_node(10, 0));
    chain.nodes.push_back(make_node(20, 0));
    chain.nodes.push_back(make_node(30, 1));
    chain.nodes.push_back(make_node(40, 1));

    pipeline.chains.push_back(chain);
    return pipeline;
}

// =============================================================================
// Three Host Pipeline Helpers
// =============================================================================

inline Pipeline create_three_host_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "ThreeHostPipeline";

    ChainDefinition chain{};
    chain.id = 1;
    chain.name = "Chain1";
    chain.nodes.push_back(make_node(10, 0));
    chain.nodes.push_back(make_node(20, 1));
    chain.nodes.push_back(make_node(30, 2));

    pipeline.chains.push_back(chain);
    return pipeline;
}

// =============================================================================
// Multi-Chain Pipeline Helpers
// =============================================================================

inline Pipeline create_two_chain_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "TwoChainPipeline";

    ChainDefinition chain1{};
    chain1.id = 1;
    chain1.name = "Chain1";
    chain1.nodes.push_back(make_node(10, 0));

    ChainDefinition chain2{};
    chain2.id = 2;
    chain2.name = "Chain2";
    chain2.nodes.push_back(make_node(20, 0));

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);

    return pipeline;
}

inline Pipeline create_multi_chain_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "MultiChainPipeline";

    ChainDefinition chain1{};
    chain1.id = 1;
    chain1.name = "Chain1";
    chain1.nodes.push_back(make_node(10, 0));

    ChainDefinition chain2{};
    chain2.id = 2;
    chain2.name = "Chain2";
    chain2.nodes.push_back(make_node(20, 0));
    chain2.nodes.push_back(make_node(30, 1));

    ChainDefinition chain3{};
    chain3.id = 3;
    chain3.name = "Chain3";
    chain3.nodes.push_back(make_node(40, 1));

    pipeline.chains.push_back(chain1);
    pipeline.chains.push_back(chain2);
    pipeline.chains.push_back(chain3);

    return pipeline;
}

// =============================================================================
// Edge Case Pipeline Helpers
// =============================================================================

inline Pipeline create_empty_pipeline()
{
    Pipeline pipeline{};
    pipeline.name = "EmptyPipeline";
    // No chains
    return pipeline;
}

// =============================================================================
// Component Definition Helpers
// =============================================================================

inline ChainSegmentDefinition
create_single_node_definition(NodeId node_id, HostId host_id, ChainId chain_id = 1)
{
    ChainSegmentDefinition def{};
    def.id = ChainSegmentId{.host = host_id, .chain = chain_id, .occurrence = 0};
    def.nodes.push_back(make_node(node_id, host_id));
    return def;
}

inline ChainSegmentDefinition create_multi_node_definition(ChainId chain_id = 1)
{
    ChainSegmentDefinition def{};
    def.id = ChainSegmentId{.host = 0, .chain = chain_id, .occurrence = 0};
    def.nodes.push_back(make_node(100, 0));
    def.nodes.push_back(make_node(101, 0));
    def.nodes.push_back(make_node(102, 0));
    return def;
}

inline ChainSegmentDefinition create_definition_with_downstream(ChainSegmentId dest_segment)
{
    ChainSegmentDefinition def = create_single_node_definition(100, 0);
    def.downstream = atl::Some(dest_segment);
    return def;
}

inline ChainSegmentDefinition create_definition_with_upstream(ChainSegmentId src_segment)
{
    ChainSegmentDefinition def = create_single_node_definition(200, 1);
    def.upstream = atl::Some(src_segment);
    return def;
}

} // namespace ADI::dxrt::testing
