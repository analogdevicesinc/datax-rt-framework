/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/option.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "core/mutex.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

class IioServer;

struct SinkBufferState
{
    int32_t* data = nullptr;
    int32_t write_index = 0;
    int32_t read_index = 0;
    int32_t count = 0;
    int32_t max_capacity = 0;
    uint16_t nb_channels = 0;
    uint32_t active_ch = 0;
    uint32_t channel_mask = 0;
    double iio_scale = 1.0;
    uint16_t input_channels = 0;
};

class IIOSinkNode : public Node
{
public:
    static constexpr uint16_t MAX_CHANNELS = 8;
    static constexpr uint8_t MAX_REG_ADDR = 16;

    static constexpr atl::StringView PARAM_TAP_BUFFER_SIZE = "tap_buffer_size";

    IIOSinkNode(NodeId node_id, atl::String name, IioServer* iio_server);
    ~IIOSinkNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    [[nodiscard]] double iio_scale() const { return m_buffer_state.iio_scale; }

    [[nodiscard]] SinkBufferState* get_buffer_state() { return &m_buffer_state; }

    [[nodiscard]] auto lock_buffer() { return m_circular_buffer_mutex.lock(); }

private:
    static constexpr uint32_t NB_KERNEL_BUFFERS = 2;
    static constexpr uint32_t MAX_BUFFERSIZE = 2048U;

    IioServer* m_iio_server;
    SinkBufferState m_buffer_state;

    atl::Vector<int32_t> m_circular_buffer;

    Mutex<void> m_circular_buffer_mutex;
};

} // namespace ADI::dxrt
