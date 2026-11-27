/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

// RAMP -> ExtGainNode (wraps the C gain algorithm) -> CHECK, which verifies out = 2 * in.

#include <math.h>
#include <stdio.h>

#include "core/node.hpp"
#include "core/pipeline_runner.hpp"
#include "ext_gain_node.hpp"
#include "modules/counter_node.hpp"

using namespace ADI::dxrt;

enum Nodes : NodeId
{
    NodeRamp = 0,
    NodeGain = 1,
    NodeCheck = 2,
};

static constexpr float Gain = 2.0F; // gain_P.k in algo/gain.c

static uint32_t g_checked = 0;
static uint32_t g_wrong = 0;

class CheckNode : public Node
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
        if (m_input == nullptr || m_input->is_empty()) {
            return;
        }
        // The ramp holds 0, 1, 2, ... so sample i must come out as Gain * i.
        auto ch = m_input->channel_begin<float>(0);
        for (uint32_t i = 0; i < m_input->elements_per_channel(); ++i) {
            g_wrong += fabsf(ch[i] - Gain * static_cast<float>(i)) > 1e-3F ? 1U : 0U;
            ++g_checked;
        }
        m_input->mark_empty();
    }
};

// clang-format off
static const Pipeline pipeline{
    .name = "external_algorithm",
    .chains = {{
        .id = 0,
        .name = "gain",
        .nodes = {
            {.id = NodeRamp, .host = 0, .parameters = {
                {.name = "min_value", .value = "0"},
                {.name = "max_value", .value = "255"},
                {.name = "num_samples", .value = "256"},
            }},
            {.id = NodeGain, .host = 0, .parameters = {}},
            {.id = NodeCheck, .host = 0, .parameters = {}},
        },
    }},
    .host_names = {{0, "LOCAL"}},
};
// clang-format on

int main()
{
    auto factory = NodeFactory()
                       .add<CounterNode<float>>(NodeRamp, "RAMP")
                       .add<ExtGainNode>(NodeGain, "GAIN")
                       .add<CheckNode>(NodeCheck, "CHECK");
    auto pm = create_pipeline_manager(pipeline, atl::move(factory));
    pm->set_state(ChainState::RUNNING);
    for (int i = 0; i < 8; ++i) {
        pm->poll();
    }

    const bool pass = g_checked > 0 && g_wrong == 0;
    printf("%s: %u wrong\n", pass ? "PASS" : "FAIL", g_wrong);
    return pass ? 0 : 1;
}
