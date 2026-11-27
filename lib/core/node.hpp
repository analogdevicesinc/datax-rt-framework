/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/atl.hpp"
#include "core/buffer.hpp"
#include "core/pipeline_types.hpp"

namespace ADI::dxrt {

class Node
{
public:
    Node(NodeId node_id, atl::String name) : m_id(node_id), m_name(atl::move(name)) {}

    Node(const Node&) = delete;
    Node(Node&&) = delete;
    Node& operator=(const Node&) = delete;
    Node& operator=(Node&&) = delete;
    virtual ~Node() = default;

    virtual bool configure(RcBuffer input, atl::Span<const ParameterValue> params)
    {
        m_input = atl::move(input);
        m_output = atl::make_rc<Buffer>(m_input->get_cfg());
        return true;
    }

    virtual void start() {}

    virtual void resume() {}

    virtual void poll() {}

    virtual void pause() {}

    virtual void stop() {}

    [[nodiscard]] const atl::String& get_name() const { return m_name; }

    [[nodiscard]] NodeId get_id() const { return m_id; }

    virtual RcBuffer get_output() { return m_output; }

    virtual RcBuffer get_input() { return m_input; }

    [[nodiscard]] virtual atl::Span<const DynamicParameter> get_params() const { return {}; }

    [[nodiscard]] virtual atl::String
    get_param(atl::StringView /*name*/, ChannelIndex /*ch_index*/) const
    {
        return {};
    }

    virtual void
    set_param(atl::StringView name, atl::StringView value, atl::Option<ChannelIndex> ch_index)
    {
    }

protected:
    NodeId m_id;
    atl::String m_name;
    RcBuffer m_input;
    RcBuffer m_output;
};

} // namespace ADI::dxrt
