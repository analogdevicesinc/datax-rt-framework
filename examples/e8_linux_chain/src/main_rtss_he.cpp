/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "host_config.hpp"
#include "modules/sinewave_node.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Linux Chain %s", CONFIG_BOARD_TARGET);

    auto factory = NodeFactory().add<SineWaveNode<float>>(NodeSineWave, "SineWave");

    const LinkRoute routes[] = {{.link = make_shm_link(HostHe, HostHp), .peers = {HostHp}}};
    run_host(PIPELINE, atl::move(factory), routes);
    DXRT_LOG_ERR("host loop exited");
    return 0;
}
