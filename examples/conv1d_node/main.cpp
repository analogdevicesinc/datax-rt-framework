/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

// RAMP -> mosaic's emitted conv1d in an ExternalNode -> CAPTURE, then one channel against PyTorch.

#include <float.h>
#include <stdio.h>

#include "core/node.hpp"
#include "core/pipeline_runner.hpp"
#include "golden.h"
#include "modules/counter_node.hpp"
#include "modules/external_node.hpp"
#include "rtss_he.h"

using namespace ADI::dxrt;

#define STR(x) #x
#define XSTR(x) STR(x)

enum Host : HostId
{
    HostLocal = 0
};

enum Nodes : NodeId
{
    NodeRamp = 0,
    NodeConv = 1,
    NodeCapture = 2,
};

static AlgorithmDescriptor conv_desc{
    .initialize = rtss_he_initialize,
    .step = rtss_he_step,
    .terminate = rtss_he_terminate,
    .ext_inputs = conv1d_in,
    .ext_outputs = conv1d_out,
    .num_inputs = CONV1D_NUM_INPUTS,
    .num_outputs = CONV1D_NUM_OUTPUTS,
    .element_size = CONV1D_IN_ELEMENT_SIZE,
    .in_block = CONV1D_IN_BLOCK,
    .out_block = CONV1D_OUT_BLOCK,
    .params = nullptr,
    .num_params = 0,
};

// What the next node in a chain would receive: the golden channel of ExternalNode's output.
static float g_captured[GOLDEN_L_OUT];
static uint32_t g_captured_n = 0;

class CaptureNode : public Node
{
public:
    using Node::Node;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> /*params*/) override
    {
        m_input = atl::move(input);
        return m_input != nullptr;
    }

    void poll() override
    {
        if (m_input == nullptr || m_input->is_empty() || m_input->channels() <= GOLDEN_CHANNEL) {
            return;
        }
        const uint32_t n = m_input->elements_per_channel() < GOLDEN_L_OUT
            ? m_input->elements_per_channel()
            : GOLDEN_L_OUT;
        auto ch = m_input->channel_begin<float>(GOLDEN_CHANNEL);
        for (uint32_t i = 0; i < n; ++i) {
            g_captured[i] = ch[i];
        }
        g_captured_n = n;
        m_input->mark_empty();
    }
};

// clang-format off
static const Pipeline pipeline{
    .name = "conv1d_node",
    .chains = {
        {
            .id = 0,
            .name = "conv",
            .nodes = {
                {.id = NodeRamp, .host = HostLocal, .parameters = {
                    {.name = "min_value", .value = "0"},
                    {.name = "max_value", .value = GOLDEN_RAMP_MAX},
                    {.name = "num_samples", .value = XSTR(CONV1D_IN_BLOCK)},
                }},
                {.id = NodeConv, .host = HostLocal, .parameters = {}},
                {.id = NodeCapture, .host = HostLocal, .parameters = {}},
            },
        },
    },
    .host_names = {{HostLocal, "LOCAL"}},
};
// clang-format on

int main()
{
    static_assert(GOLDEN_L_OUT == CONV1D_OUT_BLOCK, "rerun gen_golden.py");
    static_assert(GOLDEN_CHANNEL < CONV1D_NUM_OUTPUTS, "rerun gen_golden.py");

    auto factory = NodeFactory()
                       .add<CounterNode<float>>(NodeRamp, "RAMP")
                       .add<ExternalNode<float>>(NodeConv, "CONV1D", conv_desc)
                       .add<CaptureNode>(NodeCapture, "CAPTURE");
    auto pm = create_pipeline_manager(pipeline, atl::move(factory));
    pm->set_state(ChainState::RUNNING);
    for (int i = 0; i < 8; ++i) {
        pm->poll();
    }

    // RAMP reaches 1024, so the error is measured in ulps of each expected value.
    float worst = 0.0f;
    for (int i = 0; i < GOLDEN_L_OUT; ++i) {
        const float want = GOLDEN[i];
        const float scale = want > 1.0f ? want : (want < -1.0f ? -want : 1.0f);
        const float d = g_captured[i] - want;
        const float ulps = (d < 0.0f ? -d : d) / (scale * FLT_EPSILON);
        worst = ulps > worst ? ulps : worst;
    }

    const bool pass = g_captured_n == GOLDEN_L_OUT && worst <= 4.0f;
    printf(
        "%s: channel %d, %d samples, worst %.2f ulps\n",
        pass ? "PASS" : "FAIL",
        GOLDEN_CHANNEL,
        GOLDEN_L_OUT,
        static_cast<double>(worst)
    );
    return pass ? 0 : 1;
}
