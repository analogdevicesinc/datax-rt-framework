/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "alif/modules/zephyr/alif_pdm_node.hpp"
#include "alif/modules/zephyr/level_sink_node.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "host_config.hpp"
#include "modules/iio/iio_server.hpp"
#include "modules/iio/iio_sink_node.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Mic Chain %s", CONFIG_BOARD_TARGET);

    IioServer* iio_server = nullptr;
    auto factory = NodeFactory()
                       .add<AlifPdmNode>(NodeMic, "Mic")
                       .add<LevelSinkNode>(NodeLevel, "Level")
                       .add(NodeIioTap, "IIO_TAP", [&iio_server](NodeId id, atl::String name) {
                           return atl::make_unique<IIOSinkNode>(id, atl::move(name), iio_server);
                       });

    auto pipeline_manager = create_pipeline_manager(PIPELINE, atl::move(factory));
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
