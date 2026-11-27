/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/string.hpp"
#include "core/node.hpp"
extern "C" {
#include "maxim_timer.h"
#include "maxim_uart.h"
#include "maxim_uart_stdio.h"
#include "maxim_usb_uart.h"
#include "no_os_timer.h"
#include "no_os_util.h"
}

namespace ADI::dxrt {

class Buffer;

class UARTNode : public Node
{

public:
    UARTNode(NodeId id, atl::String name);

    ~UARTNode() override;

    void start() override;

    void stop() override;

    void pause() override;

    void resume() override;

    void poll() override;
};

} // namespace ADI::dxrt
