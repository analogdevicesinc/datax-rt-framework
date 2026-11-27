/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "ext_gain_node.hpp"

// Generated headers are plain C; wrap them here instead of editing generated code.
extern "C" {
#include "gain.h"
}

namespace ADI::dxrt {

static const AlgorithmParameter params[] = {
    {.name = "k", .value_ptr = &gain_P.k},
};

static const AlgorithmDescriptor descriptor{
    .initialize = gain_initialize,
    .step = gain_step,
    .terminate = gain_terminate,
    .ext_inputs = &gain_In1,
    .ext_outputs = &gain_Out1,
    .num_inputs = 1,
    .num_outputs = 1,
    .element_size = sizeof(real32_T),
    .params = params,
    .num_params = 1,
};

ExtGainNode::ExtGainNode(NodeId id, atl::String name) :
    ExternalNode<float>(id, atl::move(name), descriptor)
{
}

} // namespace ADI::dxrt
