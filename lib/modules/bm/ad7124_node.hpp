/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/option.hpp"
#include "atl/string.hpp"
#include "core/buffer.hpp"
#include "core/node.hpp"

extern "C" {
#include <ad7124.h>

#include "iio.h"
#include "iio_app.h"
#include "maxim_uart.h"
#include "no_os_gpio.h"
#include "no_os_irq.h"
#include "no_os_uart.h"
}

namespace ADI::dxrt {

struct ad7124_callback_ctx
{
    struct ad7124_dev* dev;
    Buffer* buffer;
    Buffer* backpressure;
    uint32_t buffer_size;
    uint32_t* read_idx;
    uint32_t* write_idx;
    uint8_t start_channel;
    uint8_t num_channels;
};

class AD7124Node : public Node
{
public:
    static constexpr atl::StringView PARAM_BUFFER_SIZE = "buffer_size";
    static constexpr atl::StringView PARAM_NUM_CHANNELS = "num_channels";
    static constexpr atl::StringView PARAM_SAMPLING_RATE = "sampling_rate";
    // Value format: "voltageN_voltageM;<...>" pairs, or named diagnostic sources
    static constexpr atl::StringView PARAM_CHANNEL_MAP = "channel_map";
    // Default used when PARAM_CHANNEL_MAP isn't supplied.
    static constexpr atl::StringView DEFAULT_CHANNEL_MAP = "voltage0_voltage1;voltage2_voltage3";

    AD7124Node(NodeId id, atl::String name);

    ~AD7124Node() override;

    void start() override;

    void stop() override;

    void pause() override;

    void resume() override;

    void poll() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;

    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

private:
    void consume();

    // Parses PARAM_CHANNEL_MAP ("voltageN_voltageM;...") into m_channel_ainp/m_channel_ainm
    bool parse_channel_map(atl::StringView value);

    int32_t ad7124_setup_interrupt(
        struct ad7124_dev* dev,
        Buffer* data,
        size_t buffer_size,
        uint32_t* read_index,
        uint32_t* write_index,
        uint8_t num_channels
    );


    struct ad7124_dev* m_ad7124_device;
    struct ad7124_callback_ctx m_callback_ctx;
    struct no_os_gpio_desc* m_ad7124_cs_gpio = nullptr;
    struct iio_data_buffer iio_ad7124_read_buff;
    RcBuffer m_backpressure_buffer;
    uint32_t m_write_index = 0U;
    uint32_t m_read_index = 0U;
    bool m_irq_init = false;

    // Single channel configuration max speed

    // Number of samples in the buffer
    unsigned long m_buffer_size = 128;
    // Number of channels in each buffer sample
    uint8_t m_channels = 2;
    // Sampling rate in Hz
    float m_sampling_rate = 4800.0f;

    // Per-channel AINP/AINM analog input assignment.
    uint8_t m_channel_ainp[AD7124_MAX_SETUPS] = {};
    uint8_t m_channel_ainm[AD7124_MAX_SETUPS] = {};
    bool m_has_channel_map = false;
    atl::String m_channel_map;
};
} // namespace ADI::dxrt
