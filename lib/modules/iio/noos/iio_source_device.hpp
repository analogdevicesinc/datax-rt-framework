/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include <stdint.h>

#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "modules/iio/iio_source_node.hpp"

extern "C" {
#include "iio_app.h"
#include "iio_types.h"
}

namespace ADI::dxrt {

class IioSourceDevice
{
public:
    explicit IioSourceDevice(SourceBufferState* state, atl::String name);
    ~IioSourceDevice() = default;

    IioSourceDevice(const IioSourceDevice&) = delete;
    IioSourceDevice& operator=(const IioSourceDevice&) = delete;
    IioSourceDevice(IioSourceDevice&&) = delete;
    IioSourceDevice& operator=(IioSourceDevice&&) = delete;

    iio_app_device* get_app_device() { return &m_app_device; }

private:
    static int submit(iio_device_data* dev_data);
    static int pre_enable(void* dev, uint32_t mask);
    static int post_disable(void* dev);
    static int read_cyclic(void* dev, char* buf, uint32_t len, const iio_ch_info*, intptr_t);
    static int write_cyclic(void* dev, char* buf, uint32_t len, const iio_ch_info*, intptr_t);

    SourceBufferState* m_state;
    atl::String m_name;
    uint32_t m_active_ch = 0;

    atl::Vector<iio_channel> m_channels;
    atl::Vector<atl::String> m_channel_names;
    iio_device m_descriptor{};
    iio_app_device m_app_device{};
    iio_data_buffer m_write_buff{};

    static scan_type s_scan_type;
    static iio_attribute s_channel_attrs[];
    static iio_attribute s_global_attrs[];
};

} // namespace ADI::dxrt
