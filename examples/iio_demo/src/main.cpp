/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <zephyr/kernel.h>

#include "core/logging.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "modules/counter_node.hpp"
#include "modules/gain_node.hpp"
#include "modules/iio/iio_server.hpp"
#include "modules/iio/iio_sink_node.hpp"
#include "modules/iio/iio_source_node.hpp"
#include "null_sink_node.hpp"

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);
using namespace ADI::dxrt;

enum IioNodeId : NodeId
{
    NodeCounter,
    NodeGain1,
    NodeGain2,
    NodeIioSink,
    NodeIioSource,
    NodeIioTap,
    NodeEnd,
};

static const Pipeline PIPELINE{
    .name = "IIO Demo",
    .chains = {
        {
            .id = 1,
            .name = "Chain1",
            .nodes =
                {{.id = NodeCounter},
                 {.id = NodeGain1},
                 // {.id = NODE_IIO_SOURCE, .parameters = {
                 //     {.name = "buffer_size", .value = "32"},
                 //     {.name = "nb_channels", .value = "2"},
                 // }},
                 // {.id = NodeIioSink},
                 {.id = NodeEnd}},
        },
        {
            .id = 2,
            .name = "Chain2",
            .nodes = {
                {.id = NodeCounter},
                {.id = NodeGain1},
                {.id = NodeGain2},
                // {.id = NODE_IIO_SOURCE, .parameters = {
                //     {.name = "buffer_size", .value = "32"},
                //     {.name = "nb_channels", .value = "2"},
                // }},
                {.id = NodeIioSink},
            },
        }
    },
};

int main()
{
    DXRT_LOG_INF("STARTING %s", CONFIG_BOARD_TARGET);

    IioServer* s_server = nullptr;

    // NOLINTBEGIN(bugprone-branch-clone)
    auto factory = NodeFactory()
                       .add<CounterNode<uint32_t>>(NodeCounter, "COUNTER")
                       .add<GainNode>(NodeGain1, "GAIN")
                       .add<GainNode>(NodeGain2, "GAIN")
                       .add<NullSinkNode>(NodeEnd, "CONSUMER")
                       .add(
                           NodeIioSink,
                           "IIO_SINK",
                           [&s_server](NodeId id, atl::String name) {
                               return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
                           }
                       )
                       .add(
                           NodeIioTap,
                           "IIO_TAP",
                           [&s_server](NodeId id, atl::String name) {
                               return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
                           }
                       )
                       .add(NodeIioSource, "IIO_SOURCE", [&s_server](NodeId id, atl::String name) {
                           return atl::make_unique<IIOSourceNode>(id, atl::move(name), s_server);
                       });
    // NOLINTEND(bugprone-branch-clone)

    auto pm = create_pipeline_manager(PIPELINE, atl::move(factory));
    auto iio = IioServer::create(*pm, PIPELINE);
    s_server = iio.get();

    pm->init_tap(
        NodeIioTap,
        {ParameterValue{.name = atl::String(IIOSinkNode::PARAM_TAP_BUFFER_SIZE), .value = "1024"}}
    );
    pm->set_state(ChainState::IDLE);
    pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(1));
    pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(2));


    // Poll a few times so the chains initialize
    for (int i = 0; i < 100; ++i) {
        pm->poll();
    }

    iio->init_iio();

    while (true) {
        pm->poll();
        iio->run_iio_step();
        Thread::sleep_us(10);
    }
}
