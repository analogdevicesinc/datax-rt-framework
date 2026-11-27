/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdio.h>

#include "core/logging.hpp"
#include "core/pipeline_runner.hpp"
#include "modules/counter_node.hpp"
#include "moving_average_node.hpp"

DXRT_LOG_MODULE_REGISTER(custom_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

enum Nodes : NodeId
{
    NodeCounter,
    NodeMovingAverage,
    NodeCapture
};

struct Capture
{
    float samples[4]{};
    bool received = false;
};

class CaptureNode : public Node
{
public:
    CaptureNode(NodeId id, atl::String name, Capture* capture) :
        Node(id, atl::move(name)),
        m_capture(capture)
    {
    }

    bool configure(RcBuffer input, atl::Span<const ParameterValue>) override
    {
        if (input == nullptr || input->get_cfg() != BufferConfig::deinterleaved<float>(4)) {
            DXRT_LOG_ERR("CaptureNode requires four float samples on one channel");
            return false;
        }
        m_input = atl::move(input);
        return true;
    }

    void poll() override
    {
        if (m_capture->received || m_input->is_empty()) {
            return;
        }
        auto samples = m_input->channel_begin<float>(0);
        for (uint32_t i = 0; i < 4; ++i) {
            m_capture->samples[i] = samples[i];
        }
        m_capture->received = true;
        m_input->mark_empty();
    }

private:
    Capture* m_capture;
};

static const Pipeline pipeline{
    .name = "custom_node",
    .chains =
        {
            {
                .id = 0,
                .name = "Moving average",
                .nodes =
                    {
                        {.id = NodeCounter,
                         .host = 0,
                         .parameters =
                             {
                                 {.name = "min_value", .value = "2"},
                                 {.name = "max_value", .value = "8"},
                                 {.name = "num_samples", .value = "4"},
                             }},
                        {.id = NodeMovingAverage,
                         .host = 0,
                         .parameters = {{.name = "window-size", .value = "2"}}},
                        {.id = NodeCapture, .host = 0},
                    },
            },
        },
    .host_names = {{0, "LOCAL"}},
};

int main()
{
    Capture capture;
    auto factory = NodeFactory()
                       .add<CounterNode<float>>(NodeCounter, "COUNTER")
                       .add<MovingAverageNode>(NodeMovingAverage, "MOVING_AVERAGE")
                       .add<CaptureNode>(NodeCapture, "CAPTURE", &capture);
    auto manager = create_pipeline_manager(pipeline, atl::move(factory));
    if (!manager->set_state(ChainState::RUNNING, atl::Some<ChainId>(0))) {
        DXRT_LOG_ERR("Could not request the moving-average chain");
        return 1;
    }
    for (uint32_t attempt = 0; attempt < 100 && !capture.received; ++attempt) {
        manager->poll();
    }
    if (!manager->set_state(ChainState::UNLOADED, atl::Some<ChainId>(0))) {
        DXRT_LOG_ERR("Could not unload the moving-average chain");
        return 1;
    }
    manager->poll();

    if (!capture.received) {
        DXRT_LOG_ERR("No output after 100 pipeline polls");
        return 1;
    }
    constexpr float expected[] = {1.0f, 3.0f, 5.0f, 7.0f};
    for (uint32_t i = 0; i < 4; ++i) {
        if (capture.samples[i] != expected[i]) {
            DXRT_LOG_ERR(
                "Sample %u: expected %g, got %g",
                i,
                static_cast<double>(expected[i]),
                static_cast<double>(capture.samples[i])
            );
            return 1;
        }
    }
    printf(
        "Moving average: [%g, %g, %g, %g]\n",
        static_cast<double>(capture.samples[0]),
        static_cast<double>(capture.samples[1]),
        static_cast<double>(capture.samples[2]),
        static_cast<double>(capture.samples[3])
    );
    printf("PASS: custom node produced the expected samples\n");
    return 0;
}
