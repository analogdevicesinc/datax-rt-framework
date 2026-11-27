/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "core/pipeline_manager.hpp"

namespace ADI::dxrt {

class IIOSinkNode;
class IIOSourceNode;

class IioServer
{
public:
    IioServer(PipelineManager& pm, const Pipeline& pipeline) : m_pipeline_manager(pm)
    {
        for (const auto& chain : pipeline.chains) {
            m_chain_names[chain.id] = chain.name;
        }

        pm.set_node_info_observer([this](const NodeInfoMessage& m) { handle_node_info(m); });
    }

    IioServer(const IioServer&) = delete;

    virtual ~IioServer() { m_pipeline_manager.set_node_info_observer({}); }

    static atl::UniquePtr<IioServer> create(PipelineManager& pm, const Pipeline& pipeline);


    virtual void init_iio() = 0;
    virtual void run_iio_step() = 0;

    virtual void register_source(IIOSourceNode& node) = 0;
    virtual void register_sink(IIOSinkNode& node) = 0;
    virtual void unregister(Node& node) = 0;

protected:
    using NodeInstanceKey = atl::Pair<ChainId, NodeId>;

    static atl::String
    make_device_name(const atl::String& node_name, ChainId chain_id, NodeId node_id)
    {
        return node_name + "_" + atl::String::from(chain_id) + "_" + atl::String::from(node_id);
    }

    atl::Map<ChainId, atl::String> m_chain_names;
    PipelineManager& m_pipeline_manager;

    virtual void handle_node_info(const NodeInfoMessage& msg) = 0;
};

} // namespace ADI::dxrt
