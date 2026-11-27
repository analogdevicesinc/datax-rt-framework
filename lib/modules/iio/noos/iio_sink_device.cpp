/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "modules/iio/noos/iio_sink_device.hpp"

#include <stdio.h>

#include "atl/option.hpp"
#include "core/logging.hpp"

extern "C" {
#include <errno.h>

#include "iio.h"
}

DXRT_LOG_MODULE_REGISTER(iio_sink_device, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    atl::Option<int32_t> next_active_channel(uint32_t mask, int32_t after)
    {
        for (int32_t i = after + 1; i < 32; ++i) {
            if (mask & (1U << i)) {
                return atl::Some(i);
            }
        }
        return atl::None;
    }

} // namespace

scan_type IioSinkDevice::s_scan_type = {
    .sign = 's',
    .realbits = 32,
    .storagebits = 32,
    .shift = 0,
    .is_big_endian = false,
};

iio_attribute IioSinkDevice::s_channel_attrs[] = {
    {.name = "scale",
     .priv = 0,
     .shared = IIO_SEPARATE,
     .show = [](void* dev, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
         auto* self = static_cast<IioSinkDevice*>(dev);
         return snprintf(buf, len, "%f", self->m_state->iio_scale);
     },
     .store = nullptr},
    {.name = "offset",
     .priv = 0,
     .shared = IIO_SEPARATE,
     .show = [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
         return snprintf(buf, len, "%f", 0.0);
     },
     .store = nullptr},
    {.name = "raw",
     .priv = 0,
     .shared = IIO_SEPARATE,
     .show = [](void*, char* buf, uint32_t len, const iio_ch_info*, intptr_t) -> int {
         return snprintf(buf, len, "%d", 0);
     },
     .store = nullptr},
    {.name = nullptr, .priv = 0, .shared = {}, .show = nullptr, .store = nullptr},
};

IioSinkDevice::IioSinkDevice(SinkBufferState* state, atl::String name) :
    m_state(state),
    m_name(atl::move(name))
{
    m_channels.resize(state->nb_channels);
    m_channel_names.resize(state->nb_channels);
    for (uint16_t i = 0; i < state->nb_channels; ++i) {
        m_channel_names[i] = "iio_sink_ch_" + atl::String::from(i);
        m_channels[i] = {
            .name = m_channel_names[i].c_str(),
            .ch_type = IIO_VOLTAGE,
            .channel = i,
            .channel2 = 0,
            .address = 0,
            .scan_index = i,
            .scan_type = &s_scan_type,
            .attributes = s_channel_attrs,
            .ch_out = false,
            .modified = false,
            .indexed = true,
            .diferential = false,
        };
    }

    m_descriptor.num_ch = state->nb_channels;
    m_descriptor.channels = m_channels.data();
    m_descriptor.pre_enable = pre_enable;
    m_descriptor.post_disable = post_disable;
    m_descriptor.submit = submit;
    m_descriptor.debug_reg_read = reg_read;
    m_descriptor.debug_reg_write = reg_write;

    // allocate m_output_buffer for iio; needs a separate buffer because
    // producer -> consumer can desync when changing nr of active channels
    // NOLINTBEGIN
    m_output_buffer.resize(static_cast<size_t>(state->max_capacity));
    m_read_buff.size = m_output_buffer.size() * sizeof(int32_t);
    m_read_buff.buff = m_output_buffer.data();
    // NOLINTEND

    m_app_device = IIO_APP_DEVICE(
        const_cast<char*>(m_name.c_str()), this, &m_descriptor, &m_read_buff, nullptr, nullptr
    );
}

int IioSinkDevice::pre_enable(void* dev, uint32_t mask)
{
    if (!dev) {
        return -ENODEV;
    }

    auto* self = static_cast<IioSinkDevice*>(dev);
    auto* state = self->m_state;

    if (state->channel_mask != mask) {
        DXRT_LOG_INF(
            "Channel mask changed 0x%X -> 0x%X, resetting buffer", state->channel_mask, mask
        );
        state->write_index = 0;
        state->read_index = 0;
        state->count = 0;
    }
    state->channel_mask = mask;
    state->active_ch = mask;
    self->m_fed = false;
    return 0;
}

int IioSinkDevice::post_disable(void* dev)
{
    if (!dev) {
        return -ENODEV;
    }

    auto* self = static_cast<IioSinkDevice*>(dev);
    self->m_state->active_ch = 0;
    return 0;
}

int IioSinkDevice::submit(iio_device_data* dev_data)
{
    if (!dev_data) {
        return -ENODEV;
    }

    auto* self = static_cast<IioSinkDevice*>(dev_data->dev);
    auto* state = self->m_state;

    if (!state->data) {
        DXRT_LOG_ERR("No buffer allocated");
        return -ENODEV;
    }

    if (dev_data->buffer->size > static_cast<uint32_t>(state->max_capacity) * sizeof(int32_t)) {
        DXRT_LOG_ERR("Requested buffer size exceeds maximum capacity");
        return -ENODATA;
    }

    // NOLINTBEGIN
    const int32_t samples_available = state->count;
    const int32_t samples_needed = dev_data->buffer->samples * state->input_channels;
    self->m_fed = self->m_fed || samples_available > 0;
    if (!self->m_fed) {
        // Nothing fed the sink since the buffer was enabled (e.g. no tap set): send zeros, as
        // iiod retries an -EAGAIN forever and serves nothing else meanwhile
        const auto num_scans = dev_data->buffer->size / dev_data->buffer->bytes_per_scan;
        int32_t zeros[IIOSinkNode::MAX_CHANNELS] = {};
        for (size_t scan = 0; scan < num_scans; ++scan) {
            iio_buffer_push_scan(dev_data->buffer, zeros);
        }
        return static_cast<int32_t>(num_scans);
    }
    if (samples_available < samples_needed) {
        DXRT_LOG_ERR(
            "Not enough samples: available=%d, needed=%d", samples_available, samples_needed
        );
        return -EAGAIN;
    }
    // NOLINTEND
    const auto num_scans = dev_data->buffer->size / dev_data->buffer->bytes_per_scan;
    const auto num_channels = state->input_channels;

    for (size_t scan = 0; scan < num_scans; ++scan) {
        int32_t scan_buf[IIOSinkNode::MAX_CHANNELS] = {};
        int32_t out_idx = 0;
        auto ch = next_active_channel(state->active_ch, -1);

        for (size_t j = 0; j < num_channels; ++j) {
            if (ch.is_some() && static_cast<size_t>(ch.get_unsafe()) == j) {
                scan_buf[out_idx++] = state->data[state->read_index];
                ch = next_active_channel(state->active_ch, ch.get_unsafe());
            }
            state->read_index = (state->read_index + 1) % state->max_capacity;
            --state->count;
        }
        iio_buffer_push_scan(dev_data->buffer, scan_buf);
    }

    if (state->count < state->max_capacity / 4) {
        DXRT_LOG_DBG("Buffer status: %d/%d samples", state->count, state->max_capacity);
    }
    return static_cast<int32_t>(num_scans);
}

int IioSinkDevice::reg_read(void* dev, uint32_t reg_index, uint32_t* readval)
{
    auto* self = static_cast<IioSinkDevice*>(dev);
    if (!self || reg_index >= 16) {
        return -EINVAL;
    }
    *readval = self->m_reg[reg_index];
    return 0;
}

int IioSinkDevice::reg_write(void* dev, uint32_t reg_index, uint32_t writeval)
{
    auto* self = static_cast<IioSinkDevice*>(dev);
    if (!self || reg_index >= 16) {
        return -EINVAL;
    }
    self->m_reg[reg_index] = static_cast<uint8_t>(writeval);
    return 0;
}

} // namespace ADI::dxrt
