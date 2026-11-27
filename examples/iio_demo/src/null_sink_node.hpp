/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

class NullSinkNode : public Node
{
public:
    NullSinkNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    ~NullSinkNode() override = default;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        m_input = atl::move(input);
        m_output = nullptr;
        return true;
    }

    void poll() override
    {
        if (!m_input->is_filled()) {
            return;
        }

        m_input->mark_empty();
    }
};

} // namespace ADI::dxrt
