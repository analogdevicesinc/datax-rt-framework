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
#include "modules/gain_node.hpp"
#include "modules/posix/uart_stream_port.hpp"
#include "modules/thread_per_task_executor.hpp"

using namespace ADI::dxrt;

int main()
{
    DXRT_LOG_INF("Hello E8 Linux Chain A32, PC on %s", A32_USB_TTY);

    auto usb = atl::make_unique<PosixUartPort>(A32_USB_TTY, USB_BAUD);
    if (!usb->is_open()) {
        DXRT_LOG_ERR("cannot open %s: BASE kernel with g_serial.n_ports=2?", A32_USB_TTY);
        return 1;
    }
    auto pc_link = atl::make_rc<StreamLink>(HostA32, atl::move(usb), PIPELINE.manager_host);
    pc_link->set_handshake_timeout(WAIT_FOREVER_MS);

    auto factory = NodeFactory().add<GainNode>(NodeGainA32, "GainA32");

    // The PC first: the HP sends LOAD as soon as this host's ring is up, so the PC has to be up
    // by then
    const LinkRoute routes[] = {
        {.link = pc_link, .peers = {HostPc}},
        {.link = make_shm_link(HostA32, HostHp), .peers = {HostHp}},
    };
    // A thread per segment: when the PC stops reading, only the gain's thread blocks on it. This
    // one keeps draining the HP's ring (the newest block wins), so the HP never waits on it.
    if (!run_host(PIPELINE, atl::move(factory), routes, atl::make_rc<ThreadPerTaskExecutor>())) {
        DXRT_LOG_ERR("links failed: dxrt-shm in the devicetree, run as root?");
        return 1;
    }
    DXRT_LOG_ERR("host loop exited");
    return 1;
}
