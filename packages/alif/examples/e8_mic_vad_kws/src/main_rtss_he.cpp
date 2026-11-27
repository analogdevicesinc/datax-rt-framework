/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "alif/modules/zephyr/micronet/micronet_vad_node.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "host_config.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Mic VAD/KWS %s", CONFIG_BOARD_TARGET);

    auto factory = NodeFactory().add<MicroNetVadNode>(NodeVad, "VAD");
    const LinkRoute routes[] = {{.link = make_link(HostHe), .peers = {HostHp}}};
    run_host(PIPELINE, atl::move(factory), routes);
    DXRT_LOG_ERR("host loop exited");
    return 0;
}
