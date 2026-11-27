/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

// Proves CounterNode/SineWaveNode/ExternalNode can be instantiated for sample types
// never explicitly instantiated in their .cpp files, now that they're header-only templates.

#include <stdint.h>

#include "atl/memory.hpp"
#include "core/buffer.hpp"
#include "framework/test_entry.hpp"
#include "framework/test_utilities.hpp"
#include "modules/counter_node.hpp"
#include "modules/external_node.hpp"
#include "modules/sinewave_node.hpp"

using namespace ADI::dxrt;
using namespace testing;

TEST_CASE(counter_node_multiple_instantiations)
{
    CounterNode<int16_t> counter_int16_a(1, "counter16_a");
    CounterNode<int16_t> counter_int16_b(2, "counter16_b");
    CounterNode<float> counter_float(3, "counter_float");

    counter_int16_a.set_param("min_value", "0", atl::None);
    counter_int16_a.set_param("max_value", "100", atl::None);
    counter_int16_a.set_param("num_samples", "8", atl::None);
    counter_int16_b.set_param("num_samples", "4", atl::None);
    counter_float.set_param("num_samples", "16", atl::None);

    ASSERT_TRUE(counter_int16_a.configure(nullptr, {}));
    ASSERT_TRUE(counter_int16_b.configure(nullptr, {}));
    ASSERT_TRUE(counter_float.configure(nullptr, {}));
    counter_int16_a.poll();
    counter_int16_b.poll();
    counter_float.poll();

    auto counter_int16_a_output = counter_int16_a.get_output();
    auto counter_int16_b_output = counter_int16_b.get_output();
    auto counter_float_output = counter_float.get_output();
    ASSERT_NOT_NULL(counter_int16_a_output);
    ASSERT_NOT_NULL(counter_int16_b_output);
    ASSERT_NOT_NULL(counter_float_output);

    ASSERT_EQ(counter_int16_a_output->elements_per_channel(), 8U);
    ASSERT_EQ(counter_int16_b_output->elements_per_channel(), 4U);
    ASSERT_EQ(counter_float_output->elements_per_channel(), 16U);
}

TEST_CASE(sinewave_node_multiple_instantiations)
{
    SineWaveNode<int16_t> sine_int16_a(4, "sine16_a");
    SineWaveNode<int16_t> sine_int16_b(5, "sine16_b");
    SineWaveNode<float> sine_float(6, "sine_float");

    sine_int16_a.set_param("amplitude", "1000", atl::None);
    sine_int16_a.set_param("num_samples", "16", atl::None);
    sine_int16_b.set_param("num_samples", "8", atl::None);
    sine_float.set_param("num_samples", "32", atl::None);

    ASSERT_TRUE(sine_int16_a.configure(nullptr, {}));
    ASSERT_TRUE(sine_int16_b.configure(nullptr, {}));
    ASSERT_TRUE(sine_float.configure(nullptr, {}));
    sine_int16_a.poll();
    sine_int16_b.poll();
    sine_float.poll();

    auto sine_int16_a_output = sine_int16_a.get_output();
    auto sine_int16_b_output = sine_int16_b.get_output();
    auto sine_float_output = sine_float.get_output();
    ASSERT_NOT_NULL(sine_int16_a_output);
    ASSERT_NOT_NULL(sine_int16_b_output);
    ASSERT_NOT_NULL(sine_float_output);

    ASSERT_EQ(sine_int16_a_output->elements_per_channel(), 16U);
    ASSERT_EQ(sine_int16_b_output->elements_per_channel(), 8U);
    ASSERT_EQ(sine_float_output->elements_per_channel(), 32U);
}

namespace {

int16_t g_ext_int16_a_in[4];
int16_t g_ext_int16_a_out[4];
int16_t g_ext_int16_b_in[4];
int16_t g_ext_int16_b_out[4];
float g_ext_float_in[4];
float g_ext_float_out[4];

void ext_int16_a_step()
{
    for (int i = 0; i < 4; ++i) {
        g_ext_int16_a_out[i] = static_cast<int16_t>(g_ext_int16_a_in[i] * 2);
    }
}

void ext_int16_b_step()
{
    for (int i = 0; i < 4; ++i) {
        g_ext_int16_b_out[i] = static_cast<int16_t>(g_ext_int16_b_in[i] * 2);
    }
}

void ext_float_step()
{
    for (int i = 0; i < 4; ++i) {
        g_ext_float_out[i] = g_ext_float_in[i] * 2.0f;
    }
}

} // namespace

TEST_CASE(external_node_multiple_instantiations)
{
    AlgorithmDescriptor int16_a_desc{};
    int16_a_desc.step = ext_int16_a_step;
    int16_a_desc.ext_inputs = g_ext_int16_a_in;
    int16_a_desc.ext_outputs = g_ext_int16_a_out;
    int16_a_desc.num_inputs = 1;
    int16_a_desc.num_outputs = 1;
    int16_a_desc.element_size = sizeof(int16_t);
    int16_a_desc.in_block = 4;
    int16_a_desc.out_block = 4;

    AlgorithmDescriptor int16_b_desc{};
    int16_b_desc.step = ext_int16_b_step;
    int16_b_desc.ext_inputs = g_ext_int16_b_in;
    int16_b_desc.ext_outputs = g_ext_int16_b_out;
    int16_b_desc.num_inputs = 1;
    int16_b_desc.num_outputs = 1;
    int16_b_desc.element_size = sizeof(int16_t);
    int16_b_desc.in_block = 4;
    int16_b_desc.out_block = 4;

    AlgorithmDescriptor float_desc{};
    float_desc.step = ext_float_step;
    float_desc.ext_inputs = g_ext_float_in;
    float_desc.ext_outputs = g_ext_float_out;
    float_desc.num_inputs = 1;
    float_desc.num_outputs = 1;
    float_desc.element_size = sizeof(float);
    float_desc.in_block = 4;
    float_desc.out_block = 4;

    ExternalNode<int16_t> ext_int16_a(7, "ext16_a", int16_a_desc);
    ExternalNode<int16_t> ext_int16_b(8, "ext16_b", int16_b_desc);
    ExternalNode<float> ext_float(9, "ext_float", float_desc);

    auto int16_in_cfg = BufferConfig::deinterleaved<int16_t>(4, 1);
    RcBuffer int16_input = atl::make_rc<Buffer>(int16_in_cfg);
    auto int16_in_it = int16_input->channel_begin<int16_t>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        int16_in_it[i] = static_cast<int16_t>(i);
    }
    auto int16_b_in_cfg = BufferConfig::deinterleaved<int16_t>(4, 1);
    RcBuffer int16_b_input = atl::make_rc<Buffer>(int16_b_in_cfg);
    auto int16_b_in_it = int16_b_input->channel_begin<int16_t>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        int16_b_in_it[i] = static_cast<int16_t>(i);
    }

    auto float_in_cfg = BufferConfig::deinterleaved<float>(4, 1);
    RcBuffer float_input = atl::make_rc<Buffer>(float_in_cfg);
    auto float_in_it = float_input->channel_begin<float>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        float_in_it[i] = static_cast<float>(i);
    }

    ASSERT_TRUE(ext_int16_a.configure(int16_input, {}));
    ASSERT_TRUE(ext_int16_b.configure(int16_b_input, {}));
    ASSERT_TRUE(ext_float.configure(float_input, {}));
    int16_input->mark_filled();
    int16_b_input->mark_filled();
    float_input->mark_filled();
    ext_int16_a.poll();
    ext_int16_b.poll();
    ext_float.poll();

    auto int16_output = ext_int16_a.get_output();
    auto int16_b_output = ext_int16_b.get_output();
    auto float_output = ext_float.get_output();
    ASSERT_NOT_NULL(int16_output);
    ASSERT_NOT_NULL(int16_b_output);
    ASSERT_NOT_NULL(float_output);
    auto int16_out_it = int16_output->channel_begin<int16_t>(0);
    auto int16_b_out_it = int16_b_output->channel_begin<int16_t>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        ASSERT_EQ(int16_out_it[i], static_cast<int16_t>(i * 2));
        ASSERT_EQ(int16_b_out_it[i], static_cast<int16_t>(i * 2));
    }
    auto float_out_it = float_output->channel_begin<float>(0);
    for (uint32_t i = 0; i < 4; ++i) {
        ASSERT_EQ(float_out_it[i], static_cast<float>(i * 2));
    }
}

TEST_CASE(template_node_headers_need_no_consumer_logging_registration)
{
    CounterNode<uint8_t> counter(10, "counter8");

    ASSERT_TRUE(counter.configure(nullptr, {}));
    ASSERT_TRUE(counter.get_output() != nullptr);
}
