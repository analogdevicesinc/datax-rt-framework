/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <new>

#include <mxc_sys.h>

#include "core/logging.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "modules/bm/ad7124_node.hpp"
#include "modules/bpf_node.hpp"
#include "modules/counter_node.hpp"
#include "modules/gain_node.hpp"
#include "modules/iio/iio_server.hpp"
#include "modules/iio/iio_sink_node.hpp"
#include "target/maxim/max32690/console.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

enum NodeIds : NodeId
{
    NodeAd7124 = 1,
    NodeGain = 2,
    NodeBpf = 3,
    NodeIioSink = 4,
    NodeIioTap = 5,
    NodeCounter = 6,
};

static const Pipeline PIPELINE{
    .name = "No-OS Demo",
    .chains = {
        {
            .id = 1,
            .name = "Chain1",
            .nodes = {
                {.id = NodeAd7124,
                 .parameters =
                     {
                         {.name = "buffer_size", .value = "256"},
                         {.name = "num_channels", .value = "2"},
                         {.name = "sampling_rate", .value = "9600"},
                     }},
                {.id = NodeGain,
                 .parameters =
                     {
                         {.name = "scale_linear", .value = "2"},
                     }},
                // {.id = NodeBpf,
                //  .parameters =
                //      {
                //          {.name = "bpf_lower_freq", .value = "700"},
                //          {.name = "bpf_upper_freq", .value = "1200"},
                //      }},
                {.id = NodeIioSink},
            },
        },
    },
};

int main()
{
    MXC_SYS_Clock_Select(MXC_SYS_CLOCK_IPO);
    SystemCoreClockUpdate();
    init_console();

    IioServer* s_server = nullptr;

    // NOLINTBEGIN(bugprone-branch-clone)
    auto factory = NodeFactory()
                       .add<AD7124Node>(NodeAd7124, "AD7124")
                       .add<GainNode>(NodeGain, "GAIN")
                       .add<BPFNode>(NodeBpf, "BPF")
                       .add<CounterNode<uint32_t>>(NodeCounter, "COUNTER")
                       .add(
                           NodeIioSink,
                           "IIO_SINK",
                           [&s_server](NodeId id, atl::String name) {
                               return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
                           }
                       )
                       .add(NodeIioTap, "IIO_TAP", [&s_server](NodeId id, atl::String name) {
                           return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
                       });
    // NOLINTEND(bugprone-branch-clone)

    auto pm = create_pipeline_manager(PIPELINE, atl::move(factory));
    auto iio = IioServer::create(*pm, PIPELINE);
    s_server = iio.get();

    pm->init_tap(
        NodeIioTap,
        {ParameterValue{.name = atl::String(IIOSinkNode::PARAM_TAP_BUFFER_SIZE), .value = "256"}}
    );
    pm->set_state(ChainState::IDLE, atl::Some<ChainId>(1));
    pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(1));

    for (int i = 0; i < 10; i++) {
        pm->poll();
    }

    iio->init_iio();

    DXRT_LOG_INF("No-OS Demo started. Polling pipeline manager...");

    while (true) {
        pm->poll();
        iio->run_iio_step();
    }
}
