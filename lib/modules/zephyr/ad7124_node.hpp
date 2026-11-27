/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifdef CONFIG_ADC_AD7124
#    pragma once

#    include <zephyr/drivers/gpio.h>

#    include "atl/string.hpp"
#    include "core/node.hpp"
#    include "core/semaphore.hpp"

namespace ADI::dxrt {

class Buffer;

struct ad7124_callback_ctx
{
    gpio_callback gpio_callback_data;
    k_work work;
    Semaphore buf_ready;
    Buffer* buffer;
    Buffer* backpressure;
    uint32_t* write_idx;
    uint32_t num_channels;
    uint32_t current_ch;
};

class AD7124Node : public Node
{

public:
    static constexpr atl::StringView PARAM_BUFFER_SIZE = "buffer_size";
    static constexpr atl::StringView PARAM_SAMPLING_RATE = "sampling_rate";
    static constexpr atl::StringView PARAM_NUM_CHANNELS = "num_channels";
    static constexpr atl::StringView PARAM_CHANNEL_MAP = "channel_map";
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
    static constexpr uint8_t MAX_CHANNELS =
        8; // added here because the driver only exposes AD7124_MAX_SETUPS in adc_ad7124.c

    void consume();
    bool parse_channel_map(atl::StringView value);

    ad7124_callback_ctx m_callback_ctx;
    // struct iio_app_device device;
    // struct iio_data_buffer iio_ad7124_read_buff;
    RcBuffer m_backpressure_buffer;
    uint32_t m_write_index = 0U;
    uint32_t buffer_count = 0U;
    uint32_t m_buffer_size = 64U;
    uint32_t m_sampling_rate = 4800U;
    uint32_t m_num_channels = 2U;
    uint32_t m_buf_fill_timeout_ms = 100U;
    uint8_t m_channel_ainp[MAX_CHANNELS] = {};
    uint8_t m_channel_ainm[MAX_CHANNELS] = {};
    bool m_has_channel_map = false;
    atl::String m_channel_map;
};
} // namespace ADI::dxrt

#endif
