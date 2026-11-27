/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include <stdio.h>

#include "core/cooperative_executor.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline.hpp"
#include "core/pipeline_manager.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "modules/counter_node.hpp"
#include "modules/gain_node.hpp"
#include "modules/in_process_link.hpp"
#include "modules/thread_per_task_executor.hpp"


using namespace ADI::dxrt;

enum Host : HostId
{
    HostIdController,
    HostIdWorker1,
    HostIdWorker2
};

enum NodeIds : NodeId
{
    NodeControllerCounter,
    NodeControllerGain,
    NodeWorker1Gain1,
    NodeWorker1Gain2,
    NodeWorker2Gain
};

// clang-format off
static const Pipeline pipeline{
    .name = "Test",
    .chains = {
        {
            .id = 0,
            .name = "Chain 1",
            .nodes = {
                {.id = NodeControllerCounter, .host = HostIdController},
                {.id = NodeWorker1Gain1, .host = HostIdWorker1, .parameters = {{.name="scale", .value="2", .channel=atl::Some<uint8_t>(2)}}},
                {.id = NodeWorker1Gain2, .host = HostIdWorker1},
                {.id = NodeControllerGain, .host = HostIdController},
                {.id = NodeWorker2Gain, .host = HostIdWorker2},
            },
            .chain_parameters = {{.name="scale", .value="1.1"}}
        },
        {
            .id = 1,
            .name = "Chain 2",
            .nodes = atl::Vector<NodeDefinition>({
                {.id = NodeControllerCounter, .host = HostIdController},
                {.id = NodeWorker1Gain1, .host = HostIdWorker1, .parameters = {{.name="scale", .value="3"}}},
                {.id = NodeWorker2Gain, .host = HostIdWorker2},
            })
        }
    },
    .host_names = {{HostIdController, "Controller"}, {HostIdWorker1, "Worker1"}, {HostIdWorker2, "Worker2"}},
};
// clang-format on

static NodeFactory make_factory()
{
    return NodeFactory()
        .add<CounterNode<uint32_t>>(NodeControllerCounter, "Controller_CounterNode")
        .add<GainNode>(NodeControllerGain, "Controller_GainNode")
        .add<GainNode>(NodeWorker1Gain1, "Worker1_GainNode1")
        .add<GainNode>(NodeWorker1Gain2, "Worker1_GainNode2")
        .add<GainNode>(NodeWorker2Gain, "Worker2_GainNode");
}

static void run_chain(PipelineManager* pm, ChainId chain_id, int iterations)
{
    printf("\n=== Running Chain %u ===\n", chain_id);

    // Auto-progression: set_state(RUNNING) steps through UNLOADED -> IDLE -> PAUSED -> RUNNING
    if (!pm->set_state(ChainState::RUNNING, atl::Some(chain_id))) {
        printf("ERROR: Unknown chain %u\n", chain_id);
        return;
    }

    printf("=== Running Chain %u for %d iterations ===\n", chain_id, iterations);
    for (int i = 0; i < iterations; ++i) {
        pm->poll();
        Thread::sleep_ms(10);
    }

    printf("=== Unloading Chain %u ===\n", chain_id);
    if (!pm->set_state(ChainState::UNLOADED, atl::Some(chain_id))) {
        printf("ERROR: Unknown chain %u\n", chain_id);
    }
    for (int i = 0; i < 5; ++i) {
        pm->poll();
        Thread::sleep_ms(10);
    }
}

static auto s_bus = atl::make_rc<InProcessLink::Bus>();

static void controller_main()
{
    auto hosts = pipeline.get_unique_hosts();
    auto controller_link = atl::make_rc<InProcessLink>(HostIdController, s_bus);
    controller_link->connect(hosts);
    auto factory = make_factory();
    auto pm = create_pipeline_manager(
        pipeline, atl::move(factory), controller_link, atl::make_rc<ThreadPerTaskExecutor>()
    );

    constexpr int ITERATIONS_PER_CHAIN = 10;

    // Run Chain 1
    run_chain(pm.get(), 0, ITERATIONS_PER_CHAIN);

    // Switch to Chain 2
    run_chain(pm.get(), 1, ITERATIONS_PER_CHAIN);

    // Switch back to Chain 1
    run_chain(pm.get(), 0, ITERATIONS_PER_CHAIN);

    // Let children drain their command queues before shutdown
    for (int i = 0; i < 100; ++i) {
        pm->poll();
        Thread::sleep_ms(10);
    }

    printf("\n=== All chain switching complete, shutting down ===\n");
}

static void worker1_main()
{
    auto worker1_link = atl::make_rc<InProcessLink>(HostIdWorker1, s_bus);
    auto factory = make_factory();
    run_host(pipeline, atl::move(factory), worker1_link, atl::make_rc<ThreadPerTaskExecutor>());
}

static void worker2_main()
{
    auto worker2_link = atl::make_rc<InProcessLink>(HostIdWorker2, s_bus);
    auto factory = make_factory();
    run_host(pipeline, atl::move(factory), worker2_link, atl::make_rc<CooperativeExecutor>());
}

int main()
{
    auto worker1_handle = Thread::spawn(&worker1_main);
    auto worker2_handle = Thread::spawn(&worker2_main);

    Thread::sleep_ms(50);

    controller_main();

    worker1_handle.join();
    worker2_handle.join();
    printf("Done!\n");
    return 0;
}
