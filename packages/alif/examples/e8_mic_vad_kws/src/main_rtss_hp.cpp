/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "alif/modules/zephyr/alif_pdm_node.hpp"
#include "alif/modules/zephyr/kws/kws_node.hpp"
#include "alif/modules/zephyr/leds.hpp"
#include "alif/modules/zephyr/vad_control_node.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "host_config.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Mic VAD/KWS %s (manager)", CONFIG_BOARD_TARGET);
    if (!init_leds()) {
        DXRT_LOG_WRN("LEDs not available");
    }

    // The control node switches the tap through the manager, created after the factory
    PipelineManager* pm_ptr = nullptr;
    auto factory = NodeFactory()
                       .add<AlifPdmNode>(NodeMic, "MIC")
                       .add(
                           NodeVadControl,
                           "VAD_CTRL",
                           [&pm_ptr](NodeId id, atl::String name) -> atl::UniquePtr<Node> {
                               return atl::make_unique<VadControlNode>(
                                   id, atl::move(name), *pm_ptr, VAD_CHAIN_ID, NodeMic
                               );
                           }
                       )
                       .add<KwsNode>(NodeKws, "KWS");
    const LinkRoute routes[] = {{.link = make_link(HostHp), .peers = {HostHe}}};
    auto pipeline_manager = create_pipeline_manager(PIPELINE, atl::move(factory), routes);
    if (!pipeline_manager) {
        DXRT_LOG_ERR("link to the HE failed");
        return -1;
    }
    pm_ptr = pipeline_manager.get();

    pipeline_manager->init_tap(NodeKws, kws_params());
    DXRT_LOG_INF("starting the VAD chain, KWS waits for speech");
    pipeline_manager->set_state(ChainState::RUNNING, atl::Some(VAD_CHAIN_ID));
    while (true) {
        pipeline_manager->poll();
        Thread::yield();
    }
}
