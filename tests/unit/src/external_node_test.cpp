/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "modules/external_node.hpp"

#include "atl/memory.hpp"
#include "core/buffer.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;

namespace {

int g_step_calls = 0;
float g_ext_in[4];
float g_ext_out[4];

void count_step()
{
    g_step_calls++;
}

} // namespace

TEST_CASE(external_node_steps_once_per_block)
{
    AlgorithmDescriptor desc{};
    desc.step = count_step;
    desc.ext_inputs = g_ext_in;
    desc.ext_outputs = g_ext_out;
    desc.num_inputs = 1;
    desc.num_outputs = 1;
    desc.element_size = sizeof(float);
    desc.in_block = 4;
    desc.out_block = 4;
    ExternalNode<float> ext(1, "ext_count", desc);

    RcBuffer input = atl::make_rc<Buffer>(BufferConfig::deinterleaved<float>(4, 1));
    auto input_it = input->channel_begin<float>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        input_it[i] = static_cast<float>(i);
    }
    ASSERT_TRUE(ext.configure(input, {}));

    input->mark_filled();
    ext.poll();
    ASSERT_EQ(g_step_calls, 1);

    // The output was taken, but no new block arrived.
    ext.get_output()->mark_empty();
    ext.poll();
    ASSERT_EQ(g_step_calls, 1);
}
