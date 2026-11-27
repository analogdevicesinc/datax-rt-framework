/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/string.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

class Buffer;

class UARTNode : public Node
{

public:
    UARTNode(NodeId id, atl::String name);

    ~UARTNode() override;

    void start() override;

    void stop() override;

    void pause() override;

    void resume() override;

    void poll() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

private:
    Buffer m_read_buf;
};

} // namespace ADI::dxrt