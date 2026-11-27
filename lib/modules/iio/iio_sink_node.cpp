/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/iio/iio_sink_node.hpp"

#include <stdint.h>

#include "atl/algorithm.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"
#include "core/pipeline_types.hpp"
#include "modules/iio/iio_server.hpp"

DXRT_LOG_MODULE_REGISTER(iiosink_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

static constexpr double DOUBLE_TO_INT_SCALE = 1000000.0;

IIOSinkNode::IIOSinkNode(NodeId node_id, atl::String name, IioServer* iio_server) :
    Node(node_id, atl::move(name)),
    m_iio_server(iio_server)
{
    m_buffer_state.max_capacity = static_cast<int32_t>(MAX_BUFFERSIZE * NB_KERNEL_BUFFERS);
}

IIOSinkNode::~IIOSinkNode()
{
    stop();
    if (m_iio_server) {
        m_iio_server->unregister(*this);
    }
}

void IIOSinkNode::poll()
{
    // A failed configure() leaves no input, and the tap segment runs anyway.
    if (m_input == nullptr || !m_input->is_filled()) {
        return;
    }

    if (m_buffer_state.channel_mask == 0) {
        return;
    }

    const uint32_t samples_available = m_input->elements();
    const auto free_space =
        static_cast<uint32_t>(m_buffer_state.max_capacity - m_buffer_state.count);
    if (samples_available > free_space) {
        return;
    }

    auto _guard = m_circular_buffer_mutex.lock();

    const uint32_t num_channels = m_input->get_cfg().channels_count;
    const uint32_t elems_per_ch = m_input->get_cfg().elements_per_channel;
    const uint32_t elem_size = m_input->get_cfg().element_size;
    const bool is_fp = m_input->get_cfg().is_floating_point;
    const bool is_interleaved = m_input->layout() == BufferLayout::Interleaved;

    bool overflow = false;
    for (uint32_t s = 0; s < elems_per_ch && !overflow; ++s) {
        for (uint32_t ch = 0; ch < num_channels; ++ch) {
            if (m_buffer_state.count >= m_buffer_state.max_capacity) {
                DXRT_LOG_ERR("Buffer overflow: should not happen");
                overflow = true;
                break;
            }

            const uint32_t src_idx = is_interleaved ? s * num_channels + ch : ch * elems_per_ch + s;

            if (is_fp && elem_size == sizeof(double)) {
                auto val = reinterpret_cast<double*>(m_input->data())[src_idx]; // NOLINT
                m_circular_buffer[static_cast<size_t>(m_buffer_state.write_index)] =
                    static_cast<int32_t>(val * DOUBLE_TO_INT_SCALE);
            } else if (is_fp) {
                auto val = reinterpret_cast<float*>(m_input->data())[src_idx]; // NOLINT
                m_circular_buffer[static_cast<size_t>(m_buffer_state.write_index)] =
                    static_cast<int32_t>(val * static_cast<float>(DOUBLE_TO_INT_SCALE));
            } else {
                m_circular_buffer[static_cast<size_t>(m_buffer_state.write_index)] = // NOLINT
                    reinterpret_cast<int32_t*>(m_input->data())[src_idx]; // NOLINT
            }

            m_buffer_state.write_index =
                (m_buffer_state.write_index + 1) % m_buffer_state.max_capacity;
            ++m_buffer_state.count;
        }
    }

    if (m_buffer_state.count > (m_buffer_state.max_capacity * 3) / 4) {
        DXRT_LOG_DBG(
            "Buffer status: %d/%d samples", m_buffer_state.count, m_buffer_state.max_capacity
        );
    }
    m_input->mark_empty();
}

bool IIOSinkNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    auto tap_buffer_size_param =
        atl::find_if(params.begin(), params.end(), [](const ParameterValue& value) {
            return value.name == PARAM_TAP_BUFFER_SIZE;
        });

    if (input == nullptr) {
        if (tap_buffer_size_param == params.end()) {
            DXRT_LOG_ERR("IIOSinkNode requires an input buffer");
            return false;
        }

        auto tap_buffer_size = tap_buffer_size_param->value.parse<uint32_t>();
        if (tap_buffer_size.is_none()) {
            DXRT_LOG_ERR("invalid tap buffer size");
            return false;
        }

        input = atl::make_rc<Buffer>(
            BufferConfig::deinterleaved<int32_t>(tap_buffer_size.get_unsafe(), MAX_CHANNELS)
        );
    }

    m_input = atl::move(input);
    // NOLINTBEGIN
    m_buffer_state.nb_channels = m_input->channels();
    m_buffer_state.input_channels = m_input->channels();
    m_buffer_state.max_capacity =
        static_cast<int32_t>(MAX_BUFFERSIZE * NB_KERNEL_BUFFERS * m_buffer_state.nb_channels);
    // NOLINTEND
    m_buffer_state.iio_scale =
        m_input->get_cfg().is_floating_point ? (1.0 / DOUBLE_TO_INT_SCALE) : 1.0;

    m_circular_buffer.resize(static_cast<size_t>(m_buffer_state.max_capacity), 0);
    m_buffer_state.data = m_circular_buffer.data();

    if (m_buffer_state.channel_mask == 0) {
        for (uint16_t i = 0; i < m_buffer_state.nb_channels; ++i) {
            m_buffer_state.channel_mask |= (1U << i);
        }
    }

    if (m_iio_server) {
        m_iio_server->register_sink(*this);
    }
    return true;
}
