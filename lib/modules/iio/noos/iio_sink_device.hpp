/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/array.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "modules/iio/iio_sink_node.hpp"

extern "C" {
#include "iio_app.h"
#include "iio_types.h"
}

namespace ADI::dxrt {

class IioSinkDevice
{
public:
    explicit IioSinkDevice(SinkBufferState* state, atl::String name);
    ~IioSinkDevice() = default;

    IioSinkDevice(const IioSinkDevice&) = delete;
    IioSinkDevice& operator=(const IioSinkDevice&) = delete;
    IioSinkDevice(IioSinkDevice&&) = delete;
    IioSinkDevice& operator=(IioSinkDevice&&) = delete;

    iio_app_device* get_app_device() { return &m_app_device; }

private:
    static int submit(iio_device_data* dev_data);
    static int pre_enable(void* dev, uint32_t mask);
    static int post_disable(void* dev);
    static int reg_read(void* dev, uint32_t reg_index, uint32_t* readval);
    static int reg_write(void* dev, uint32_t reg_index, uint32_t writeval);

    SinkBufferState* m_state;
    atl::String m_name;
    atl::Array<uint8_t, 16> m_reg{};
    // Whether the sink got any samples since the buffer was enabled
    bool m_fed = false;

    atl::Vector<iio_channel> m_channels;
    atl::Vector<atl::String> m_channel_names;
    atl::Vector<int32_t> m_output_buffer;
    iio_device m_descriptor{};
    iio_app_device m_app_device{};
    iio_data_buffer m_read_buff{};

    static scan_type s_scan_type;
    static iio_attribute s_channel_attrs[];
};

} // namespace ADI::dxrt
