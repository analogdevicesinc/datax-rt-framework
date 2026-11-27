/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "core/mutex.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

class IioServer;

struct SourceBufferState
{
    int32_t* circular_buffer = nullptr;
    int32_t* iio_data_buffer = nullptr;
    int32_t write_index = 0;
    int32_t read_index = 0;
    int32_t count = 0;
    int32_t capacity = 0;
    int32_t max_capacity = 0;
    uint32_t buffer_size = 0;
    uint8_t nb_channels = 0;
    bool cyclic = false;
    Buffer* node_buffer = nullptr;
};

class IIOSourceNode : public Node
{
public:
    explicit IIOSourceNode(NodeId id, atl::String name, IioServer* iio_server);
    ~IIOSourceNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;
    atl::RcPtr<Buffer> get_output() override;

    [[nodiscard]] SourceBufferState* get_buffer_state() { return &m_buffer_state; }

    [[nodiscard]] auto lock_buffer() { return m_circular_buffer_mutex.lock(); }

private:
    static constexpr uint32_t MAX_BUFFERSIZE = 1024U;
    static constexpr uint32_t NB_KERNEL_BUFFERS = 2U;

    IioServer* m_iio_server;
    SourceBufferState m_buffer_state;

    uint32_t m_buffer_size = 0U;
    uint8_t m_nb_of_channels = 0U;

    atl::Vector<int32_t> m_node_iio_buffer;
    atl::Vector<int32_t> m_iio_data_buffer;
    Mutex<void> m_circular_buffer_mutex;
};

} // namespace ADI::dxrt
