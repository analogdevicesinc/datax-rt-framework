/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/pipeline.hpp"

#include "atl/map.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(pipeline, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

using atl::None;
using atl::Some;

atl::Vector<ChainSegmentDefinition> Pipeline::split_chain_into_segments(
    const ChainDefinition& chain
)
{
    atl::Vector<ChainSegmentDefinition> segments;

    if (chain.nodes.empty()) {
        return segments;
    }

    atl::Map<HostId, uint16_t> host_occurrence;
    HostId current_host = chain.nodes[0].host;

    ChainSegmentId first_seg_id{
        .host = current_host, .chain = chain.id, .occurrence = host_occurrence[current_host]++
    };

    ChainSegmentDefinition current{
        .id = first_seg_id, .nodes = {}, .upstream = None, .downstream = None
    };

    for (size_t i = 0; i < chain.nodes.size(); ++i) {
        const auto& node = chain.nodes[i];
        bool is_last = (i == chain.nodes.size() - 1);
        bool host_changed =
            current.nodes.back()
                .map([&node](const NodeDefinition& last) { return last.host != node.host; })
                .get_or(false);

        if (host_changed) {
            ChainSegmentId next_seg_id{
                .host = node.host, .chain = chain.id, .occurrence = host_occurrence[node.host]++
            };

            current.downstream = Some(next_seg_id);
            ChainSegmentId pushed_id = current.id;
            segments.push_back(atl::move(current));

            current = ChainSegmentDefinition{
                .id = next_seg_id, .nodes = {}, .upstream = Some(pushed_id), .downstream = None
            };
        }

        current.nodes.push_back(node);

        if (is_last) {
            segments.push_back(atl::move(current));
        }
    }

    return segments;
}

atl::Vector<HostId> Pipeline::get_unique_hosts() const
{
    atl::Vector<HostId> hosts;
    for (const auto& chain : chains) {
        for (const auto& node : chain.nodes) {
            bool found = false;
            for (const auto& h : hosts) {
                if (h == node.host) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                hosts.push_back(node.host);
            }
        }
    }
    return hosts;
}

bool Pipeline::validate() const
{
    bool valid = true;

    // Check for duplicate chain IDs
    atl::Vector<ChainId> seen_ids;
    for (const auto& chain : chains) {
        if (seen_ids.contains(chain.id)) {
            DXRT_LOG_ERR("Duplicate chain ID %u", chain.id);
            valid = false;
        }
        seen_ids.push_back(chain.id);

        // Check for empty chains (no nodes)
        if (chain.nodes.empty()) {
            DXRT_LOG_ERR("Chain %u has no nodes", chain.id);
            valid = false;
        }
    }

    // Check for duplicate node IDs per chain
    for (const auto& chain : chains) {
        atl::Vector<NodeId> seen_node_ids;
        for (const auto& node : chain.nodes) {
            if (seen_node_ids.contains(node.id)) {
                DXRT_LOG_ERR("Duplicate node ID %u in chain %u", node.id, chain.id);
                valid = false;
            }
            seen_node_ids.push_back(node.id);
        }
    }

    {
        auto hosts = get_unique_hosts();
        if (!hosts.empty()) {
            bool found = false;
            for (const auto& h : hosts) {
                if (h == manager_host) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                DXRT_LOG_ERR("manager_host %u is not a pipeline host", manager_host);
                valid = false;
            }
        }
    }

    return valid;
}

atl::String Pipeline::get_host_name(const HostId host_id) const
{
    for (const auto& [hid, hname] : host_names) {
        if (hid == host_id) {
            return hname;
        }
    }
    return atl::String("Host ") + atl::String::from(host_id);
}

} // namespace ADI::dxrt
