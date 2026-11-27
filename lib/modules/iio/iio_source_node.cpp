/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "modules/iio/iio_source_node.hpp"

#include "atl/algorithm.hpp"
#include "core/logging.hpp"
#include "modules/iio/iio_server.hpp"

DXRT_LOG_MODULE_REGISTER(iio_source_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

IIOSourceNode::IIOSourceNode(NodeId id, atl::String name, IioServer* iio_server) :
    Node(id, atl::move(name)),
    m_iio_server(iio_server)
{
}

IIOSourceNode::~IIOSourceNode()
{
    stop();
    if (m_iio_server) {
        m_iio_server->unregister(*this);
    }
}

bool IIOSourceNode::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> params)
{
    for (const auto& param : params) {
        if (param.name == "buffer_size") {
            auto size = param.value.parse<uint32_t>();
            if (size.is_some() && size <= atl::Some(MAX_BUFFERSIZE)) {
                m_buffer_size = size.get_unsafe();
            } else {
                DXRT_LOG_ERR(
                    "Invalid buffersize %.*s (max=%u)",
                    static_cast<int>(param.value.size()),
                    param.value.c_str(),
                    MAX_BUFFERSIZE
                );
                return false;
            }
        } else if (param.name == "nb_channels") {
            auto channels = param.value.parse<uint8_t>();
            if (channels.is_some() && channels <= atl::Some<uint8_t>(16)) {
                m_nb_of_channels = channels.get_unsafe();
            } else {
                DXRT_LOG_ERR(
                    "Invalid number of channels %.*s (max=16)",
                    static_cast<int>(param.value.size()),
                    param.value.c_str()
                );
                return false;
            }
        }
    }

    return true;
}

void IIOSourceNode::poll()
{
    if (!m_output || m_output->is_filled()) {
        return;
    }
    if (!m_buffer_state.circular_buffer) {
        return;
    }

    const int32_t samples_available = m_buffer_state.count;
    const auto samples_needed = static_cast<int32_t>(m_output->get_cfg().elements());
    if (samples_available < samples_needed) {
        return;
    }

    const uint32_t elem_count = m_output->get_cfg().elements_per_channel;
    const uint32_t num_channels = m_output->get_cfg().channels_count;

    for (uint32_t ch = 0; ch < num_channels; ch++) {
        auto* ch_data = m_output->channel_data<int32_t>(ch);
        for (uint32_t j = 0; j < elem_count; j++) {
            size_t src_idx = static_cast<size_t>(j) * num_channels + ch;
            ch_data[j] = m_node_iio_buffer
                [(static_cast<size_t>(m_buffer_state.read_index) + src_idx)
                 % static_cast<size_t>(m_buffer_state.capacity)];
        }
    }

    const uint32_t total_read = elem_count * num_channels;
    if (m_buffer_state.cyclic) {
        m_buffer_state.read_index = static_cast<int32_t>(
            (static_cast<uint32_t>(m_buffer_state.read_index) + total_read)
            % static_cast<uint32_t>(m_buffer_state.capacity)
        );
    } else {
        m_buffer_state.read_index = static_cast<int32_t>(
            (static_cast<uint32_t>(m_buffer_state.read_index) + total_read)
            % static_cast<uint32_t>(m_buffer_state.max_capacity)
        );
        m_buffer_state.count -= static_cast<int32_t>(total_read);
    }

    // Notify listeners that buffer is filled
    m_output->mark_filled();
}

atl::RcPtr<Buffer> IIOSourceNode::get_output()
{
    if (m_output) {
        return m_output;
    }

    auto cfg = BufferConfig::deinterleaved<int32_t>(m_buffer_size, m_nb_of_channels);
    m_output = atl::make_rc<Buffer>(cfg);

    m_buffer_state.capacity = static_cast<int32_t>(m_nb_of_channels * m_buffer_size);
    m_buffer_state.max_capacity = static_cast<int32_t>(
        atl::min(MAX_BUFFERSIZE * m_nb_of_channels, MAX_BUFFERSIZE * NB_KERNEL_BUFFERS)
    );
    m_buffer_state.nb_channels = m_nb_of_channels;
    m_buffer_state.buffer_size = m_buffer_size;
    m_buffer_state.node_buffer = m_output.get();

    m_node_iio_buffer.resize(static_cast<size_t>(m_buffer_state.max_capacity), 0);
    m_iio_data_buffer.resize(static_cast<size_t>(m_buffer_state.max_capacity), 0);
    m_buffer_state.circular_buffer = m_node_iio_buffer.data();
    m_buffer_state.iio_data_buffer = m_iio_data_buffer.data();

    if (m_iio_server) {
        m_iio_server->register_source(*this);
    }
    return m_output;
}
