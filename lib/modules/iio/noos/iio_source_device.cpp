/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "modules/iio/noos/iio_source_device.hpp"

#include <stdio.h>
#include <stdlib.h>

#include "core/logging.hpp"

extern "C" {
#include <errno.h>

#include "iio.h"
}

DXRT_LOG_MODULE_REGISTER(iio_source_device, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

scan_type IioSourceDevice::s_scan_type = {
    .sign = 's',
    .realbits = 32,
    .storagebits = 32,
    .shift = 0,
    .is_big_endian = false,
};

iio_attribute IioSourceDevice::s_channel_attrs[] = {
    {.name = nullptr, .priv = 0, .shared = {}, .show = nullptr, .store = nullptr},
};

iio_attribute IioSourceDevice::s_global_attrs[] = {
    {.name = "cyclic",
     .priv = 0,
     .shared = {},
     .show = IioSourceDevice::read_cyclic,
     .store = IioSourceDevice::write_cyclic},
    {.name = nullptr, .priv = 0, .shared = {}, .show = nullptr, .store = nullptr},
};

IioSourceDevice::IioSourceDevice(SourceBufferState* state, atl::String name) :
    m_state(state),
    m_name(atl::move(name))
{
    m_channels.resize(state->nb_channels);
    m_channel_names.resize(state->nb_channels);
    for (uint8_t i = 0; i < state->nb_channels; ++i) {
        m_channel_names[i] = "iio_source_ch_" + atl::String::from(i);
        m_channels[i] = {
            .name = m_channel_names[i].c_str(),
            .ch_type = IIO_VOLTAGE,
            .channel = i,
            .channel2 = 0,
            .address = 0,
            .scan_index = i,
            .scan_type = &s_scan_type,
            .attributes = s_channel_attrs,
            .ch_out = true,
            .modified = false,
            .indexed = true,
            .diferential = false,
        };
    }

    m_descriptor.num_ch = state->nb_channels;
    m_descriptor.channels = m_channels.data();
    m_descriptor.attributes = s_global_attrs;
    m_descriptor.pre_enable = pre_enable;
    m_descriptor.post_disable = post_disable;
    m_descriptor.submit = submit;

    // NOLINTBEGIN
    m_write_buff.size = state->max_capacity * sizeof(int32_t);
    m_write_buff.buff = state->iio_data_buffer;
    // NOLINTEND

    m_app_device = IIO_APP_DEVICE(
        const_cast<char*>(m_name.c_str()), this, &m_descriptor, nullptr, &m_write_buff, nullptr
    );
}

int IioSourceDevice::pre_enable(void* dev, uint32_t mask)
{
    if (!dev) {
        return -ENODEV;
    }
    auto* self = static_cast<IioSourceDevice*>(dev);
    self->m_active_ch = mask;
    return 0;
}

int IioSourceDevice::post_disable(void* dev)
{
    if (!dev) {
        return -ENODEV;
    }
    auto* self = static_cast<IioSourceDevice*>(dev);
    self->m_active_ch = 0;
    return 0;
}

int IioSourceDevice::submit(iio_device_data* dev_data)
{
    if (!dev_data) {
        DXRT_LOG_ERR("No device data available");
        return -ENODEV;
    }

    auto* self = static_cast<IioSourceDevice*>(dev_data->dev);
    auto* state = self->m_state;

    bool is_crnt_push_cyclic = dev_data->buffer->cyclic_info.is_cyclic;
    bool is_prev_push_cyclic = state->cyclic;

    if (is_crnt_push_cyclic || (is_prev_push_cyclic && !is_crnt_push_cyclic)) {
        state->read_index = 0;
        state->write_index = 0;
        state->count = 0;
    }

    if (dev_data->buffer->size > static_cast<uint32_t>(state->max_capacity) * sizeof(int32_t)) {
        DXRT_LOG_ERR("Received buffer size exceeds maximum allowed capacity");
        return -EINVAL;
    }

    const size_t num_channels = dev_data->buffer->bytes_per_scan / sizeof(int32_t);
    if (num_channels != state->node_buffer->get_cfg().channels_count) {
        DXRT_LOG_ERR(
            "Mismatch in number of channels received %zu, expected %u",
            num_channels,
            state->node_buffer->get_cfg().channels_count
        );
        return -EINVAL;
    }

    if (!state->circular_buffer || state->capacity == 0) {
        DXRT_LOG_ERR("Circular buffer not initialized");
        return -ENODEV;
    }

    const uint32_t scans_to_write = dev_data->buffer->size / dev_data->buffer->bytes_per_scan;
    const auto count = static_cast<uint32_t>(state->count);
    // NOLINTBEGIN
    const uint32_t samples_needed = scans_to_write * state->node_buffer->get_cfg().channels_count;
    const uint32_t samples_available = state->max_capacity - count;
    if (samples_available < samples_needed) {
        DXRT_LOG_ERR(
            "Dropping push command because Kernel buffer full (need %u, have %u)",
            samples_needed,
            samples_available
        );
        return -ENODATA;
    }
    state->capacity = samples_needed;
    // NOLINTEND
    auto next_ch = [](uint32_t mask, int32_t after) -> int32_t {
        after++;
        mask >>= after;
        if (!mask) {
            return -1;
        }
        while (!(mask & 1)) {
            after++;
            mask >>= 1;
        }
        return after;
    };

    int32_t ch = -1;
    int32_t k = 0;
    constexpr int32_t MAX_CHANNELS = 16;
    int32_t buff[MAX_CHANNELS];

    for (uint32_t i = 0; i < scans_to_write; i++) {
        int ret = iio_buffer_pop_scan(dev_data->buffer, buff);
        if (ret) {
            return ret;
        }

        ch = next_ch(self->m_active_ch, -1);
        for (uint32_t j = 0; j < state->node_buffer->get_cfg().channels_count; j++) {
            if (j == static_cast<uint32_t>(ch)) {
                state->circular_buffer[state->write_index] = buff[k];
                k++;
                ch = next_ch(self->m_active_ch, ch);
            } else {
                state->circular_buffer[state->write_index] = 0;
            }
            state->write_index = (state->write_index + 1) % state->max_capacity;
            state->count = state->count + 1;
        }
        k = 0;
    }

    if (is_crnt_push_cyclic) {
        return -EINVAL;
    }
    return 0;
}

int IioSourceDevice::read_cyclic(void* dev, char* buf, uint32_t len, const iio_ch_info*, intptr_t)
{
    if (!dev) {
        return -ENODEV;
    }
    auto* self = static_cast<IioSourceDevice*>(dev);
    return snprintf(buf, len, "%s", self->m_state->cyclic ? "1" : "0");
}

int IioSourceDevice::write_cyclic(void* dev, char* buf, uint32_t len, const iio_ch_info*, intptr_t)
{
    if (!dev) {
        return -ENODEV;
    }
    auto* self = static_cast<IioSourceDevice*>(dev);
    self->m_state->cyclic = (atoi(buf) != 0);
    return static_cast<int>(len);
}

} // namespace ADI::dxrt
