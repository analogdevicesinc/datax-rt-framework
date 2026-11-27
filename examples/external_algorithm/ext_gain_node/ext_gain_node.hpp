/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "modules/external_node.hpp"

namespace ADI::dxrt {

// Glue between the gain algorithm and the framework.
class ExtGainNode : public ExternalNode<float>
{
public:
    ExtGainNode(NodeId id, atl::String name);
};

} // namespace ADI::dxrt
