/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(main, DXRT_LOG_LEVEL);

#include "alif/modules/bayer_bin_node.hpp"
#include "alif/modules/zephyr/camera/camera_node.hpp"
#include "alif/modules/zephyr/person/person_detect_node.hpp"
#include "alif/modules/zephyr/udp_frame_sink_node.hpp"
#include "core/node_factory.hpp"
#include "core/pipeline_runner.hpp"
#include "core/thread.hpp"
#include "host_config.hpp"
#include "modules/zephyr/pipeline_shell.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Camera %s", CONFIG_BOARD_TARGET);

    auto factory = NodeFactory()
                       .add<CameraNode>(NodeCamera, "Camera")
                       .add<BayerBinNode>(NodeBin, "Bin")
                       .add<UdpFrameSinkNode>(NodeFrameSink, "FrameSink")
                       .add<PersonDetectNode>(NodeDetector, "Detector")
                       .add<UdpFrameSinkNode>(NodeDetectionSink, "DetectionSink");
    auto pipeline_manager = create_pipeline_manager(PIPELINE, atl::move(factory));
    // `dxrt ...` commands over telnet
    PipelineShell shell(*pipeline_manager, PIPELINE);
    pipeline_manager->set_state(ChainState::RUNNING);

    while (true) {
        pipeline_manager->poll();
        // Not yield(): the shell and socket service threads run at the lowest priority
        Thread::sleep_us(100);
    }
}
