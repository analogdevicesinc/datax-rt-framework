/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/set.hpp"
#include "core/pipeline_types.hpp"

namespace ADI::dxrt {

struct NodeDefinition
{
    NodeId id{};
    HostId host{};
    ParameterValues parameters{};
};

/**
 * @brief Definition of a chain (ordered list of node definitions)
 */
struct ChainDefinition
{
    ChainId id{};
    atl::String name{};
    atl::Vector<NodeDefinition> nodes{}; // Ordered list of nodes in chain
    ParameterValues chain_parameters{};
};

struct ChainSegmentDefinition
{
    ChainSegmentId id{};
    atl::Vector<NodeDefinition> nodes{};
    atl::Option<ChainSegmentId> upstream{};
    atl::Option<ChainSegmentId> downstream{};
};

/**
 * @brief Top-level pipeline containing all chain definitions
 *
 * This definition is compiled into all hosts (shared code/header).
 * Each host uses this + its HostId to compute its local segments.
 */
struct Pipeline
{
    atl::String name{};
    atl::Vector<ChainDefinition> chains{};
    atl::Vector<TopologyEdge> topology{};
    HostId manager_host{};
    atl::Vector<atl::Pair<HostId, atl::String>> host_names{};

    [[nodiscard]] atl::Vector<HostId> get_unique_hosts() const;

    [[nodiscard]] static atl::Vector<ChainSegmentDefinition> split_chain_into_segments(
        const ChainDefinition& chain
    );

    [[nodiscard]] bool validate() const;

    [[nodiscard]] atl::String get_host_name(HostId host_id) const;
};

} // namespace ADI::dxrt
