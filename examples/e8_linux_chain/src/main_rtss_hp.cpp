/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "host_config.hpp"
#include "modules/gain_node.hpp"
#include "modules/iio/iio_server.hpp"
#include "modules/iio/iio_sink_node.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Linux Chain %s (manager)", CONFIG_BOARD_TARGET);

    IioServer* iio_server = nullptr;
    auto factory = NodeFactory()
                       .add<GainNode>(NodeGainHp, "GainHP")
                       .add(NodeIioTap, "IIO_TAP", [&iio_server](NodeId id, atl::String name) {
                           return atl::make_unique<IIOSinkNode>(id, atl::move(name), iio_server);
                       });

    // Returns once the A32 has set up its ring, which it does only after the PC answered it
    DXRT_LOG_INF("waiting for the A32 (Linux) and the PC");
    const LinkRoute routes[] = {
        {.link = make_shm_link(HostHp, HostHe), .peers = {HostHe}},
        {.link = make_shm_link(HostHp, HostA32), .peers = {HostA32}},
    };
    auto pipeline_manager = create_pipeline_manager(PIPELINE, atl::move(factory), routes);
    if (!pipeline_manager) {
        DXRT_LOG_ERR("links to the HE and the A32 failed");
        return -1;
    }
    DXRT_LOG_INF("all hosts up");
    // On the iio-uart alias (UART4). Write a node device's name to the control device's "tap"
    // attribute to read that node's output through the tap.
    auto iio = IioServer::create(*pipeline_manager, PIPELINE);
    iio_server = iio.get();

    pipeline_manager->init_tap(
        NodeIioTap,
        {ParameterValue{.name = atl::String(IIOSinkNode::PARAM_TAP_BUFFER_SIZE), .value = "1024"}}
    );
    pipeline_manager->set_state(ChainState::RUNNING);

    iio->init_iio();

    while (true) {
        pipeline_manager->poll();
        iio->run_iio_step();
        Thread::yield();
    }
}
