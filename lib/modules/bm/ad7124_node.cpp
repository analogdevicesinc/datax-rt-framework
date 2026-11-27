/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/bm/ad7124_node.hpp"

#include "atl/string_utility.hpp"
#include "core/logging.hpp"
// #include "parameter.hpp"
extern "C" {
#include <math.h>

#include "ad7124_regs.h"
#include "iio.h"
#include "iio_ad7124.h"
#include "iio_app.h"
#include "inttypes.h"
#include "maxim_gpio.h"
#include "maxim_gpio_irq.h"
#include "maxim_irq.h"
#include "maxim_spi.h"
#include "maxim_uart.h"
#include "no_os_alloc.h"
#include "no_os_error.h"
#include "no_os_irq.h"
#include "no_os_uart.h"
#include "uart.h"

struct max_spi_init_param max_spi_ini = {};
struct no_os_spi_init_param spi_initial = {};
struct ad7124_init_param ad7124_initial = {};

#define MAX_SIZE_BASE_ADDR 1024

alignas(uint32_t) static uint8_t in_buff[MAX_SIZE_BASE_ADDR];
#define ADC_DDR_BASEADDR ((uint32_t) in_buff)
struct iio_app_init_param app_init_param;
}

using namespace ADI::dxrt;

DXRT_LOG_MODULE_REGISTER(ad7124_node, DXRT_LOG_LEVEL);

// TODO: platform specific- move this to a maxim param include
#define GPIO_PORT_NUMBER 0
#define GPIO_PIN_NUMBER 20
#define GPIO_IRQ_ID 0
#define NVIC_GPIO_IRQ GPIO0_IRQn
struct max_gpio_init_param vddioh_gpio_extra = {
    .vssel = MXC_GPIO_VSSEL_VDDIOH,
};
#define GPIO_EXTRA &vddioh_gpio_extra
#define MAX_BUFFERSIZE 65536U

struct no_os_irq_ctrl_desc* gpio_irq_desc;

struct no_os_callback_desc irq_callback;
struct no_os_gpio_init_param ad7124_cs_gpio_init = {
    .port = 0,
    .number = 19,
    .pull = NO_OS_PULL_NONE,
    .platform_ops = &max_gpio_ops,
    .extra = GPIO_EXTRA,
};

void irq_ad7124_read(void* ctx)
{
    auto* desc = static_cast<ad7124_callback_ctx*>(ctx);
    int32_t ret;

    ret = no_os_irq_disable(desc->dev->irq, desc->dev->irq_id);
    if (ret) {
        DXRT_LOG_ERR("Failed to disable AD7124 DRDY IRQ from ISR: %" PRId32, ret);
    }

    int32_t p_data;
    ret = ad7124_read_data(desc->dev, &p_data);
    if (ret) {
        DXRT_LOG_ERR("Failed to read AD7124 conversion data over SPI: %" PRId32, ret);
        ret = no_os_irq_enable(desc->dev->irq, desc->dev->irq_id);
        if (ret) {
            DXRT_LOG_ERR("Failed to re-enable AD7124 DRDY IRQ: %" PRId32, ret);
        }
        return;
    }

    // previously channel alignment was only checked when the buffer wraps
    // this causes misalignment when an irq is missed, so now each SPI read
    // bundles the data + ch_id and misalignment causes a sample to be discarded
    {
        auto read_channel = static_cast<uint32_t>(
            AD7124_STATUS_REG_CH_ACTIVE(desc->dev->regs[AD7124_Status].value)
        );
        auto expected_channel =
            static_cast<uint32_t>((desc->start_channel + *desc->write_idx) % desc->num_channels);
        if (read_channel != expected_channel) {
            ret = no_os_irq_enable(desc->dev->irq, desc->dev->irq_id);
            if (ret) {
                DXRT_LOG_ERR("Failed to re-enable AD7124 DRDY IRQ: %" PRId32, ret);
            }
            return;
        }
    }

    auto* currentBuffer = reinterpret_cast<int32_t*>(desc->buffer->data());
    if (currentBuffer == nullptr) {
        DXRT_LOG_ERR("AD7124 input buffer is not allocated");
        ret = no_os_irq_enable(desc->dev->irq, desc->dev->irq_id);
        if (ret) {
            DXRT_LOG_ERR("Failed to re-enable AD7124 DRDY IRQ: %" PRId32, ret);
        }
        return;
    }
    auto next = (*desc->write_idx + 1) % desc->buffer->elements();
    auto sample = static_cast<int32_t>((static_cast<uint32_t>(p_data) ^ 0x800000u) << 8);
    currentBuffer[*desc->write_idx] = sample;
    *desc->write_idx = next;
    if (*desc->write_idx == 0) {
        desc->buffer->mark_filled();
        if (desc->backpressure != nullptr && desc->backpressure->is_empty()) {
            desc->buffer->to_deinterleaved(*desc->backpressure);
            desc->backpressure->mark_filled();
        } else {
            DXRT_LOG_WRN("AD7124: backpressure buffer full, dropping buffer");
        }
    }
    ret = no_os_irq_enable(desc->dev->irq, desc->dev->irq_id);
    if (ret) {
        DXRT_LOG_ERR("Failed to re-enable AD7124 DRDY IRQ: %" PRId32, ret);
    }
}

int32_t AD7124Node::ad7124_setup_interrupt(
    struct ad7124_dev* dev,
    Buffer* data,
    size_t buffer_size,
    uint32_t* read_index,
    uint32_t* write_index,
    uint8_t num_channels
)
{
    int32_t ret;

    // Enable DATA_STATUS so the channel ID is captured atomically with each data read
    dev->regs[AD7124_ADC_Control].value |= AD7124_ADC_CTRL_REG_DATA_STATUS;
    ret = ad7124_write_register(dev, dev->regs[AD7124_ADC_Control]);
    if (ret) {
        DXRT_LOG_ERR("Failed to enable DATA_STATUS in ADC_CONTROL: %" PRId32, ret);
        return ret;
    }

    m_callback_ctx = {
        .dev = dev,
        .buffer = data,
        .backpressure = m_backpressure_buffer.get(),
        .buffer_size = buffer_size,
        .read_idx = read_index,
        .write_idx = write_index,
        .start_channel = 0,
        .num_channels = num_channels,
    };

    irq_callback = {
        .callback = &irq_ad7124_read,
        .ctx = &m_callback_ctx,
        .event = NO_OS_EVT_GPIO,
        .peripheral = NO_OS_GPIO_IRQ,
        .handle = nullptr,
    };

    // Initialize the Global Interrupt controller - IRQ controller
    struct no_os_irq_ctrl_desc* nvic_desc;
    struct no_os_irq_init_param nvic_ip = {
        .irq_ctrl_id = 0,
        .platform_ops = &max_irq_ops,
        .extra = nullptr,
    };

    ret = no_os_irq_ctrl_init(&nvic_desc, &nvic_ip);
    if (ret) {
        DXRT_LOG_ERR("Failed to initialize NVIC IRQ controller: %" PRId32, ret);
        return ret;
    }

    ret = no_os_irq_enable(nvic_desc, NVIC_GPIO_IRQ);
    if (ret) {
        DXRT_LOG_ERR("Failed to enable NVIC GPIO interrupt: %" PRId32, ret);
        return ret;
    }

    struct no_os_irq_init_param gpio_irq_ip = {
        .irq_ctrl_id = GPIO_IRQ_ID,
        .platform_ops = &max_gpio_irq_ops,
        .extra = nullptr,
    };
    ret = no_os_irq_ctrl_init(&gpio_irq_desc, &gpio_irq_ip);
    if (ret) {
        DXRT_LOG_ERR("Failed to initialize GPIO IRQ controller: %" PRId32, ret);
        return ret;
    }

    ret = no_os_irq_register_callback(gpio_irq_desc, GPIO_PIN_NUMBER, &irq_callback);
    if (ret) {
        DXRT_LOG_ERR(
            "Failed to register AD7124 DRDY callback on GPIO%u: %" PRId32, GPIO_PIN_NUMBER, ret
        );
        return ret;
    }

    ret = no_os_irq_trigger_level_set(gpio_irq_desc, GPIO_PIN_NUMBER, NO_OS_IRQ_EDGE_FALLING);
    if (ret) {
        DXRT_LOG_ERR(
            "Failed to set AD7124 DRDY trigger level on GPIO%u: %" PRId32, GPIO_PIN_NUMBER, ret
        );
        return ret;
    }

    ret = no_os_irq_set_priority(gpio_irq_desc, GPIO_PIN_NUMBER, 1);
    if (ret) {
        DXRT_LOG_ERR(
            "Failed to set AD7124 DRDY interrupt priority on GPIO%u: %" PRId32, GPIO_PIN_NUMBER, ret
        );
        return ret;
    }

    // Pull the CS pin low to prepare for the interrupts
    ret = no_os_gpio_get(&m_ad7124_cs_gpio, &ad7124_cs_gpio_init);
    if (ret) {
        DXRT_LOG_ERR("Failed to acquire AD7124 CS GPIO: %" PRId32, ret);
        return ret;
    }

    ret = no_os_gpio_direction_output(m_ad7124_cs_gpio, 1);
    if (ret) {
        DXRT_LOG_ERR("Failed to set AD7124 CS GPIO direction: %" PRId32, ret);
        return ret;
    }

    ret = no_os_gpio_set_value(m_ad7124_cs_gpio, 0);
    if (ret) {
        DXRT_LOG_ERR("Failed to set AD7124 CS GPIO low: %" PRId32, ret);
        return ret;
    }

    dev->irq = gpio_irq_desc;
    dev->irq_id = GPIO_PIN_NUMBER;

    DXRT_LOG_INF(
        "AD7124 DRDY interrupt configured on GPIO%u (buffer_size=%zu)", GPIO_PIN_NUMBER, buffer_size
    );

    return 0;
}

AD7124Node::AD7124Node(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    DXRT_LOG_DBG("AD7124Node::AD7124Node() called");
    max_spi_ini = {
        .num_slaves = 1,
        .polarity = SPI_SS_POL_LOW,
        .vssel = MXC_GPIO_VSSEL_VDDIOH,
        .dma_param = nullptr,
        .dma_rx_priority = 0,
        .dma_tx_priority = 0,
    };

    spi_initial = {
        .device_id = 3, // 0x04
        .max_speed_hz = 10000000,
        .chip_select = 0x00,
        .mode = NO_OS_SPI_MODE_3,
        .bit_order = NO_OS_SPI_BIT_ORDER_MSB_FIRST,
        .lanes = NO_OS_SPI_SINGLE_LANE,
        .platform_ops = &max_spi_ops,
        .platform_delays = {},
        .extra = &max_spi_ini,
        .parent = nullptr,
    };

    ad7124_initial = {
        .spi_init = &spi_initial,
        .regs = ad7124_init_regs_default,
        .use_crc = 0,
        .check_ready = true,
        .spi_rdy_poll_cnt = 1000,
        .mode = AD7124_CONTINUOUS,
        .active_device = ID_AD7124_8,
        .ref_en = true,
        .power_mode = AD7124_HIGH_POWER,
        .setups = {},
        .chan_map = {},
    };
}

AD7124Node::~AD7124Node()
{
    DXRT_LOG_DBG("AD7124Node::~AD7124Node() called");
}

bool AD7124Node::parse_channel_map(atl::StringView value)
{
    static constexpr atl::StringView prefix = "voltage";
    uint8_t count = 0;

    for (auto entry : atl::SplitIterator(value, ';')) {
        atl::StringView pair = entry.trim();
        if (pair.empty()) {
            continue;
        }
        if (count >= AD7124_MAX_SETUPS) {
            DXRT_LOG_ERR(
                "channel_map has more than %d entries; ignoring the rest", AD7124_MAX_SETUPS
            );
            break;
        }

        // Named internal diagnostic sources with a fixed AINP/AINM pairing as per datasheet
        if (pair == "temp_sensor") {
            m_channel_ainp[count] = AD7124_TEMP_SENSOR;
            m_channel_ainm[count] = AD7124_AVSS;
            ++count;
            continue;
        }
        if (pair == "internal_ref") {
            m_channel_ainp[count] = AD7124_IN_REF;
            m_channel_ainm[count] = AD7124_AVSS;
            ++count;
            continue;
        }
        if (pair == "avdd_monitor") {
            m_channel_ainp[count] = AD7124_AVDD_AVSS_P;
            m_channel_ainm[count] = AD7124_AVDD_AVSS_M;
            ++count;
            continue;
        }
        if (pair == "iovdd_monitor") {
            m_channel_ainp[count] = AD7124_IOVDD_DGND_P;
            m_channel_ainm[count] = AD7124_IOVDD_DGND_M;
            ++count;
            continue;
        }
        if (pair == "aldo_monitor") {
            m_channel_ainp[count] = AD7124_ALDO_AVSS_P;
            m_channel_ainm[count] = AD7124_ALDO_AVSS_M;
            ++count;
            continue;
        }
        if (pair == "dldo_monitor") {
            m_channel_ainp[count] = AD7124_DLDO_DGND_P;
            m_channel_ainm[count] = AD7124_DLDO_DGND_M;
            ++count;
            continue;
        }
        if (pair == "signal_chain_20mv") {
            m_channel_ainp[count] = AD7124_V_20MV_P;
            m_channel_ainm[count] = AD7124_V_20MV_M;
            ++count;
            continue;
        }

        auto sep = pair.find('_');
        if (!sep.is_some()) {
            DXRT_LOG_ERR(
                "Invalid channel_map entry '%.*s' (expected 'voltageN_voltageM' or a named "
                "diagnostic channel)",
                static_cast<int>(pair.size()),
                pair.data()
            );
            return false;
        }

        atl::StringView ainp_token = pair.substr(0, sep.get_unsafe()).get_unsafe().trim();
        atl::StringView ainm_token = pair.substr(sep.get_unsafe() + 1).get_unsafe().trim();

        if (!ainp_token.starts_with(prefix) || !ainm_token.starts_with(prefix)) {
            DXRT_LOG_ERR(
                "Invalid channel_map entry '%.*s' (expected 'voltageN_voltageM')",
                static_cast<int>(pair.size()),
                pair.data()
            );
            return false;
        }

        auto ainp_index = ainp_token.substr(prefix.size()).get_unsafe().parse<uint32_t>();
        auto ainm_index = ainm_token.substr(prefix.size()).get_unsafe().parse<uint32_t>();
        if (!ainp_index.is_some() || !ainm_index.is_some() || ainp_index.get_unsafe() > 15
            || ainm_index.get_unsafe() > 15) {
            DXRT_LOG_ERR(
                "Invalid channel_map entry '%.*s' (voltage index must be 0-15)",
                static_cast<int>(pair.size()),
                pair.data()
            );
            return false;
        }

        // The AD7124's mux allows this (it would just write the same value to
        // AINP and AINM), but such a channel always reads ~0V. Assume is an
        // invalid configuration.
        if (ainp_index.get_unsafe() == ainm_index.get_unsafe()) {
            DXRT_LOG_ERR(
                "Invalid channel_map entry '%.*s' (AINP and AINM must differ)",
                static_cast<int>(pair.size()),
                pair.data()
            );
            return false;
        }

        m_channel_ainp[count] = static_cast<uint8_t>(ainp_index.get_unsafe());
        m_channel_ainm[count] = static_cast<uint8_t>(ainm_index.get_unsafe());
        ++count;
    }

    if (count == 0) {
        DXRT_LOG_ERR("channel_map parameter did not contain any valid entries");
        return false;
    }

    m_channels = count;
    m_has_channel_map = true;
    m_channel_map = atl::String(value);
    DXRT_LOG_INF("AD7124 channel_map parsed: %d differential channel(s) configured", count);
    return true;
}

bool AD7124Node::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> params)
{
    DXRT_LOG_DBG("AD7124Node::configure() called");
    // Deferred until every parameter has been scanned so channel_map always takes precedence
    // over num_channels, regardless of which one appears first in the parameter list.
    // Precedence order:
    // 1. channel_map
    //    2. - num_channels
    //       - buffer size
    //       - sampling_rate
    atl::Option<atl::StringView> channel_map_value = atl::None;
    for (const auto& p : params) {
        if (p.name == PARAM_BUFFER_SIZE) {
            auto v = p.value.parse<uint32_t>();
            if (v.is_some()) {
                auto val = v.get_unsafe();
                if (val == 0) {
                    DXRT_LOG_ERR("buffer_size must be > 0, ignoring");
                } else {
                    m_buffer_size = val;
                }
            }
        } else if (p.name == PARAM_NUM_CHANNELS) {
            auto v = p.value.parse<uint32_t>();
            if (v.is_some()) {
                auto val = v.get_unsafe();
                if (val == 0 || val > AD7124_MAX_SETUPS) {
                    DXRT_LOG_ERR(
                        "num_channels %u out of range [1, %d], ignoring", val, AD7124_MAX_SETUPS
                    );
                } else {
                    m_channels = static_cast<uint8_t>(val);
                }
            }
        } else if (p.name == PARAM_SAMPLING_RATE) {
            auto v = p.value.parse<float>();
            if (v.is_some()) {
                auto val = v.get_unsafe();
                if (val <= 0.0f) {
                    DXRT_LOG_ERR("sampling_rate must be > 0, ignoring");
                } else {
                    m_sampling_rate = val;
                }
            }
        } else if (p.name == PARAM_CHANNEL_MAP) {
            channel_map_value = atl::StringView(p.value);
        }
    }
    if (channel_map_value.is_some() && !parse_channel_map(channel_map_value.get_unsafe())) {
        DXRT_LOG_ERR("Ignoring invalid channel_map parameter; using default channel wiring");
    }

    if (m_channels > AD7124_MAX_SETUPS) {
        m_channels = AD7124_MAX_SETUPS;
    }

    DXRT_LOG_DBG(
        "Configuring AD7124: buffer_size=%lu, channels=%u, sampling_rate=%.2f",
        m_buffer_size,
        m_channels,
        static_cast<double>(m_sampling_rate)
    );

    // Falls back to DEFAULT_CHANNEL_MAP (channels 0/1) unless a channel_map parameter already
    // populated m_channel_ainp/m_channel_ainm above;
    if (!m_has_channel_map) {
        uint8_t requested_channels = m_channels;
        parse_channel_map(DEFAULT_CHANNEL_MAP);
        if (requested_channels > m_channels) {
            m_channels = requested_channels;
        }
        for (uint8_t i = 2; i < m_channels; i++) {
            m_channel_ainp[i] = static_cast<uint8_t>(2 * i);
            m_channel_ainm[i] = static_cast<uint8_t>(2 * i + 1);
        }
    }

    for (int i = 0; i < m_channels; i++) {
        ad7124_initial.chan_map[i] = {
            .channel_enable = true,
            .setup_sel = static_cast<uint8_t>(i),
            .ain = {
                .ainp = static_cast<ad7124_analog_input>(m_channel_ainp[i]),
                .ainm = static_cast<ad7124_analog_input>(m_channel_ainm[i]),
            },
        };
        ad7124_initial.setups[i] = {
            .bi_unipolar = true,
            .burnout = AD7124_BURNOUT_OFF,
            .ref_buff = false,
            .ain_buff = true,
            .ref_source = INTERNAL_REF,
            .pga = AD7124_PGA_1,
        };
    }
    for (int i = m_channels; i < AD7124_MAX_SETUPS; i++) {
        ad7124_initial.chan_map[i] = {};
        ad7124_initial.setups[i] = {};
    }

    int32_t ret;
    ret = ad7124_setup(&m_ad7124_device, &ad7124_initial);
    if (ret) {
        DXRT_LOG_ERR("AD7124 device setup failed: %" PRId32, ret);
        return false;
    }

    for (int i = 0; i < m_channels; i++) {
        ret = ad7124_set_odr(m_ad7124_device, m_sampling_rate, static_cast<int16_t>(i));
        if (ret) {
            DXRT_LOG_ERR("AD7124 set_odr failed for channel %d: %" PRId32, i, ret);
            return false;
        }
    }

    iio_ad7124_read_buff.buff = reinterpret_cast<int32_t*>(in_buff);
    iio_ad7124_read_buff.size = MAX_SIZE_BASE_ADDR;
    iio_ad7124_device.num_ch = m_channels;
    for (int i = 0; i < AD7124_MAX_SETUPS; i++) {
        iio_ad7124_device.channels[i].scan_type = nullptr;
    }

    m_input = atl::make_rc<Buffer>(BufferConfig::interleaved<int32_t>(m_buffer_size, m_channels));
    BufferConfig output_cfg = BufferConfig::deinterleaved<int32_t>(m_buffer_size, m_channels);
    m_output = atl::make_rc<Buffer>(output_cfg);
    m_backpressure_buffer = atl::make_rc<Buffer>(output_cfg);

    m_write_index = 0;

    ret = ad7124_setup_interrupt(
        m_ad7124_device,
        m_input.get(),
        m_buffer_size * m_channels * sizeof(int32_t),
        &m_read_index,
        &m_write_index,
        m_channels
    );
    if (ret) {
        DXRT_LOG_ERR("AD7124 interrupt setup failed: %" PRId32, ret);
        return false;
    }

    DXRT_LOG_DBG("AD7124 configuration complete");

    return true;
}

atl::Span<const DynamicParameter> AD7124Node::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_SAMPLING_RATE, .shared = DynamicParameterType::PerNode},
        {.name = PARAM_BUFFER_SIZE, .shared = DynamicParameterType::PerNode},
        {.name = PARAM_CHANNEL_MAP, .shared = DynamicParameterType::PerNode},
    };
    return params;
}

atl::String AD7124Node::get_param(atl::StringView name, ChannelIndex /*ch_index*/) const
{
    if (name == PARAM_SAMPLING_RATE) {
        return atl::String::from(m_sampling_rate);
    }
    if (name == PARAM_BUFFER_SIZE) {
        return atl::String::from(m_buffer_size);
    }
    if (name == PARAM_CHANNEL_MAP) {
        return m_channel_map;
    }
    return {};
}

void AD7124Node::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    DXRT_LOG_DBG("AD7124Node::set_param() called");
    if (name == PARAM_SAMPLING_RATE) {
        auto v = value.parse<float>();
        if (!v.is_some() || v.get_unsafe() <= 0.0f) {
            DXRT_LOG_ERR("Invalid sampling_rate: must be > 0");
            return;
        }
        m_sampling_rate = v.get_unsafe();
        if (m_input == nullptr) {
            return;
        }
        no_os_irq_disable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        for (int i = 0; i < m_channels; i++) {
            int32_t ret = ad7124_set_odr(m_ad7124_device, m_sampling_rate, static_cast<int16_t>(i));
            if (ret) {
                DXRT_LOG_ERR("AD7124 set_odr failed for channel %d: %" PRId32, i, ret);
            }
        }
        no_os_irq_enable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        return;
    }

    if (name == PARAM_BUFFER_SIZE) {
        auto v = value.parse<uint32_t>();
        if (!v.is_some() || v.get_unsafe() == 0) {
            DXRT_LOG_ERR("Invalid buffer_size: must be > 0");
            return;
        }
        m_buffer_size = v.get_unsafe();
        if (m_input == nullptr) {
            return;
        }
        no_os_irq_disable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        BufferConfig output_cfg = BufferConfig::deinterleaved<int32_t>(m_buffer_size, m_channels);
        m_input =
            atl::make_rc<Buffer>(BufferConfig::interleaved<int32_t>(m_buffer_size, m_channels));
        m_output = atl::make_rc<Buffer>(output_cfg);
        m_backpressure_buffer = atl::make_rc<Buffer>(output_cfg);
        m_write_index = 0;
        m_callback_ctx.buffer = m_input.get();
        m_callback_ctx.backpressure = m_backpressure_buffer.get();
        m_callback_ctx.buffer_size = m_buffer_size * m_channels * sizeof(int32_t);
        no_os_irq_enable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        return;
    }

    if (name == PARAM_CHANNEL_MAP) {
        if (m_input == nullptr) {
            return;
        }
        uint8_t prev_channels = m_channels;
        atl::String prev_channel_map = m_channel_map;
        uint8_t prev_ainp[AD7124_MAX_SETUPS];
        uint8_t prev_ainm[AD7124_MAX_SETUPS];
        memcpy(prev_ainp, m_channel_ainp, sizeof(m_channel_ainp));
        memcpy(prev_ainm, m_channel_ainm, sizeof(m_channel_ainm));
        m_has_channel_map = false;
        if (!parse_channel_map(value)) {
            DXRT_LOG_ERR("Ignoring invalid channel_map; keeping existing channel wiring");
            memcpy(m_channel_ainp, prev_ainp, sizeof(m_channel_ainp));
            memcpy(m_channel_ainm, prev_ainm, sizeof(m_channel_ainm));
            m_channel_map = atl::move(prev_channel_map);
            m_has_channel_map = true;
            return;
        }
        if (m_channels != prev_channels) {
            DXRT_LOG_ERR(
                "channel_map entry count (%d) does not match configured channels (%d); ignoring",
                m_channels,
                prev_channels
            );
            m_channels = prev_channels;
            memcpy(m_channel_ainp, prev_ainp, sizeof(m_channel_ainp));
            memcpy(m_channel_ainm, prev_ainm, sizeof(m_channel_ainm));
            m_channel_map = atl::move(prev_channel_map);
            m_has_channel_map = true;
            return;
        }
        no_os_irq_disable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        for (int i = 0; i < m_channels; i++) {
            struct ad7124_st_reg ch_reg = {
                .addr = static_cast<uint8_t>(AD7124_Channel_0 + i),
                .value = static_cast<int32_t>(
                    AD7124_CH_MAP_REG_CH_ENABLE | AD7124_CH_MAP_REG_SETUP(i)
                    | AD7124_CH_MAP_REG_AINP(m_channel_ainp[i])
                    | AD7124_CH_MAP_REG_AINM(m_channel_ainm[i])
                ),
                .size = 2,
                .rw = AD7124_RW,
            };
            int32_t ret = ad7124_write_register(m_ad7124_device, ch_reg);
            if (ret) {
                DXRT_LOG_ERR("Failed to update channel %d map: %" PRId32, i, ret);
            }
        }
        m_write_index = 0;
        no_os_irq_enable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        return;
    }

    // Dynamic parameter for runtime IRQ control
    if (name == "iio_sink_active_buffer") {
        int32_t mask = value.parse<int32_t>().get_or(0);
        int32_t ret;
        if (mask == 1) {
            DXRT_LOG_DBG("Enabling AD7124 DRDY interrupt via iio_sink_active_buffer");
            ret = no_os_irq_enable(gpio_irq_desc, GPIO_PIN_NUMBER);
        } else {
            DXRT_LOG_DBG("Disabling AD7124 DRDY interrupt via iio_sink_active_buffer");
            ret = no_os_irq_disable(gpio_irq_desc, GPIO_PIN_NUMBER);
        }
        if (ret) {
            DXRT_LOG_ERR(
                "Failed to %s AD7124 DRDY IRQ via iio_sink_active_buffer: %" PRId32,
                mask == 1 ? "enable" : "disable",
                ret
            );
        }
    }
}

void AD7124Node::start()
{
    DXRT_LOG_DBG("AD7124Node::start() called");
}

void AD7124Node::consume()
{
    if (m_output == nullptr) {
        return;
    }

    if (!m_output->is_empty()) {
        return;
    }

    if (m_backpressure_buffer != nullptr) {
        no_os_irq_disable(m_ad7124_device->irq, m_ad7124_device->irq_id);
        bool filled = m_backpressure_buffer->is_filled();
        if (filled) {
            if (!m_output->swap(*m_backpressure_buffer)) {
                DXRT_LOG_ERR("AD7124: output/backpressure buffer swap failed");
            }
        }
        no_os_irq_enable(m_ad7124_device->irq, m_ad7124_device->irq_id);
    } else if (!m_irq_init) {
        // no_os_irq_enable(gpio_irq_desc, GPIO_PIN_NUMBER);
        m_irq_init = true;
    }
}

void AD7124Node::poll()
{
    consume();
}

void AD7124Node::stop()
{
    DXRT_LOG_DBG("AD7124Node::stop() called");
}

void AD7124Node::pause()
{
    DXRT_LOG_DBG("AD7124Node::pause() called");
    int32_t ret = no_os_irq_disable(gpio_irq_desc, GPIO_PIN_NUMBER);
    if (ret) {
        DXRT_LOG_ERR("Failed to disable AD7124 DRDY IRQ: %" PRId32, ret);
    }
}

void AD7124Node::resume()
{
    DXRT_LOG_DBG("AD7124Node::resume() called");
    int32_t ret = no_os_irq_enable(gpio_irq_desc, GPIO_PIN_NUMBER);
    if (ret) {
        DXRT_LOG_ERR("Failed to enable AD7124 DRDY IRQ: %" PRId32, ret);
    }
}
