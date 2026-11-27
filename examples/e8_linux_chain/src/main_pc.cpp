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
#include "log_sink_node.hpp"
#include "modules/posix/uart_stream_port.hpp"

using namespace ADI::dxrt;

int main(int argc, char* argv[])
{
    if (argc < 2) {
        DXRT_LOG_ERR("usage: %s <A32 gadget tty>", argv[0]);
        return 1;
    }
    const char* port_path = argv[1];
    DXRT_LOG_INF("Hello E8 Linux Chain PC, A32 on %s", port_path);

    auto port = atl::make_unique<PosixUartPort>(port_path, USB_BAUD);
    if (!port->is_open()) {
        DXRT_LOG_ERR("cannot open %s", port_path);
        return 1;
    }
    auto link = atl::make_rc<StreamLink>(HostPc, atl::move(port), PIPELINE.manager_host);
    link->set_handshake_timeout(WAIT_FOREVER_MS);

    auto factory = NodeFactory().add<LogSinkNode>(NodeSink, "Sink");

    const LinkRoute routes[] = {{.link = link, .peers = {HostA32}}};
    run_host(PIPELINE, atl::move(factory), routes);
    DXRT_LOG_ERR("host loop exited");
    return 1;
}
