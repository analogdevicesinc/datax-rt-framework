/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifdef CONFIG_ADC_AD7124

#    include "ad7124_node.hpp"

#    include <zephyr/drivers/adc.h>
#    include <zephyr/dt-bindings/adc/ad7124-adc.h>

#    include "core/logging.hpp"
#    include "zephyr/drivers/gpio.h"

DXRT_LOG_MODULE_REGISTER(ad7124_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

#    define GPIO_PIN_IRQ 20
#    define GPIO_PIN_CS 19
#    define GPIO_PIN_DEBUG 7

#    define ADC_RESOLUTION 24

static constexpr uint8_t AD7124_MAX_CHANNELS = 8;


static const device* gpio_0_dev = DEVICE_DT_GET(DT_NODELABEL(gpio0));
static const device* gpio_2_dev = DEVICE_DT_GET(DT_NODELABEL(gpio2));
static const device* adc_dev = DEVICE_DT_GET(DT_NODELABEL(ad7124));

static void irq_ad7124_read(const device* dev, gpio_callback* cb, gpio_port_pins_t pins);

static int ad7124_init()
{
    if (!device_is_ready(adc_dev)) {
        DXRT_LOG_ERR("ADC device not ready (init_res=%d)", adc_dev->state->init_res);
        return -ENODEV;
    }
    return 0;
}

static int ad7124_setup_channels(
    uint16_t acq_time,
    uint32_t num_channels,
    const uint8_t* ainp,
    const uint8_t* ainm
)
{
    adc_channel_cfg channel_cfg[AD7124_MAX_CHANNELS];
    for (int i = 0; i < static_cast<int>(num_channels); i++) {
        channel_cfg[i] = {
            .gain = ADC_GAIN_1,
            .reference = ADC_REF_INTERNAL,
            .acquisition_time = acq_time,
            .channel_id = static_cast<uint8_t>(i),
            .differential = true,
            .input_positive = static_cast<uint8_t>(AD7124_ADC_AIN0 + ainp[i]),
            .input_negative = static_cast<uint8_t>(AD7124_ADC_AIN0 + ainm[i])
        };
        int ret = adc_channel_setup(adc_dev, &channel_cfg[i]);
        if (ret) {
            DXRT_LOG_ERR("Failed to setup ADC channel %d: %d", i, ret);
            return ret;
        }
    }
    return 0;
}

static int ad7124_irq_configure(bool enable)
{
    const auto flag = enable ? GPIO_INT_EDGE_FALLING : GPIO_INT_DISABLE;
    return gpio_pin_interrupt_configure(gpio_0_dev, GPIO_PIN_IRQ, flag);
}

static int ad7124_irq_init(gpio_callback* cb)
{
    if (!device_is_ready(gpio_0_dev)) {
        DXRT_LOG_ERR("GPIO device not ready");
        return -ENODEV;
    }

    int ret;
    if (ret = gpio_pin_configure(gpio_2_dev, GPIO_PIN_DEBUG, GPIO_OUTPUT); ret) {
        return ret;
    }

    gpio_init_callback(cb, irq_ad7124_read, BIT(GPIO_PIN_IRQ));
    if (ret = gpio_add_callback(gpio_0_dev, cb); ret) {
        return ret;
    }

    return 0;
}

static void ad7124_work_fn(struct k_work* work)
{
    auto* desc = CONTAINER_OF(work, ad7124_callback_ctx, work);

    // when irq fires, that means exactly 1 sample is ready;
    // if we request multiple samples, then the adc_read will spin until they are all ready
    // and this defeats the purpose of the irq
    int32_t sample = 0;
    const adc_sequence sequence = {
        .channels = BIT(desc->current_ch),
        .buffer = &sample,
        .buffer_size = sizeof(int32_t),
        .resolution = ADC_RESOLUTION,
    };

    int ret = adc_read(adc_dev, &sequence);
    if (ret) {
        DXRT_LOG_ERR("ADC read failed: %d", ret);
        desc->current_ch = (desc->current_ch + 1) % desc->num_channels;
        ad7124_irq_configure(true);
        return;
    }

    auto* currentBuffer = reinterpret_cast<int32_t*>(desc->buffer->data());
    if (currentBuffer == nullptr || desc->write_idx == nullptr) {
        desc->current_ch = (desc->current_ch + 1) % desc->num_channels;
        ad7124_irq_configure(true);
        return;
    }

    // ad7124 driver returns offset binary on both zephyr and noos, and xor with 0x800000u turns it
    // to 2s complement shift left with 8 bits because ad7124 has 24 bit resolution, this handles
    // both signed/unsigned data correctly.
    currentBuffer[*desc->write_idx] =
        static_cast<int32_t>((static_cast<uint32_t>(sample) ^ 0x800000u) << 8);
    *desc->write_idx = (*desc->write_idx + 1) % desc->buffer->elements();
    if (*desc->write_idx == 0) {
        desc->buffer->mark_filled();
        if (desc->backpressure != nullptr && desc->backpressure->is_empty()) {
            desc->buffer->to_deinterleaved(
                *desc->backpressure
            ); // this takes at most 5us, and running at 19.2KHz means
            // there is an interrupt every ~50us, so there is no risk
            desc->backpressure->mark_filled();
            desc->buf_ready.give();
        } else {
            DXRT_LOG_WRN("AD7124: backpressure buffer full, dropping buffer");
        }
    }

    desc->current_ch = (desc->current_ch + 1) % desc->num_channels;

    gpio_pin_set(gpio_2_dev, GPIO_PIN_DEBUG, 1);
    ad7124_irq_configure(true);
    gpio_pin_set(gpio_2_dev, GPIO_PIN_DEBUG, 0);
}

static void irq_ad7124_read(const device* dev, gpio_callback* cb, gpio_port_pins_t pins)
{
    gpio_pin_set(gpio_2_dev, GPIO_PIN_DEBUG, 1);
    ad7124_irq_configure(false);
    gpio_pin_set(gpio_2_dev, GPIO_PIN_DEBUG, 0);

    auto* desc = CONTAINER_OF(cb, ad7124_callback_ctx, gpio_callback_data);

    k_work_submit(&desc->work);
}

AD7124Node::AD7124Node(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    if (int status = ad7124_init(); status) {
        return;
    }
    if (int status = ad7124_irq_init(&m_callback_ctx.gpio_callback_data); status) {
        return;
    }
    k_work_init(&m_callback_ctx.work, ad7124_work_fn);
}

AD7124Node::~AD7124Node()
{
    ad7124_irq_configure(false);
    gpio_remove_callback(gpio_0_dev, &m_callback_ctx.gpio_callback_data);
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
        if (count >= MAX_CHANNELS) {
            DXRT_LOG_ERR("channel_map has more than %d entries; ignoring the rest", MAX_CHANNELS);
            break;
        }

        // Named internal diagnostic sources with a fixed AINP/AINM pairing as per datasheet
        if (pair == "temp_sensor") {
            m_channel_ainp[count] = AD7124_ADC_TEMP_SENSOR;
            m_channel_ainm[count] = AD7124_ADC_AVSS;
            ++count;
            continue;
        }
        if (pair == "internal_ref") {
            m_channel_ainp[count] = AD7124_ADC_INTERNAL_REF;
            m_channel_ainm[count] = AD7124_ADC_AVSS;
            ++count;
            continue;
        }
        if (pair == "avdd_monitor") {
            m_channel_ainp[count] = AD7124_ADC_AVDD_AVSS_DIV6_PLUS;
            m_channel_ainm[count] = AD7124_ADC_AVDD_AVSS_DIV6_MINUS;
            ++count;
            continue;
        }
        if (pair == "iovdd_monitor") {
            m_channel_ainp[count] = AD7124_ADC_IOVDD_DGND_DIV6_PLUS;
            m_channel_ainm[count] = AD7124_ADC_IOVDD_DGND_DIV6_MINUS;
            ++count;
            continue;
        }
        if (pair == "aldo_monitor") {
            m_channel_ainp[count] = AD7124_ADC_ALDO_AVSS_DIV6_PLUS;
            m_channel_ainm[count] = AD7124_ADC_ALDO_AVSS_DIV6_MINUS;
            ++count;
            continue;
        }
        if (pair == "dldo_monitor") {
            m_channel_ainp[count] = AD7124_ADC_DLDO_DGND_DIV6_PLUS;
            m_channel_ainm[count] = AD7124_ADC_DLDO_DGND_DIV6_MINUS;
            ++count;
            continue;
        }
        if (pair == "signal_chain_20mv") {
            m_channel_ainp[count] = AD7124_ADC_V_20MV_P;
            m_channel_ainm[count] = AD7124_ADC_V_20MV_M;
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

    m_num_channels = count;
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
            auto value = p.value.parse<uint32_t>();
            if (value.is_some()) {
                auto val = value.get_unsafe();
                if (val == 0) {
                    DXRT_LOG_ERR("buffer_size must be > 0, ignoring");
                } else {
                    m_buffer_size = val;
                }
            }
        } else if (p.name == PARAM_SAMPLING_RATE) {
            auto value = p.value.parse<uint32_t>();
            if (value.is_some()) {
                auto val = value.get_unsafe();
                if (val == 0) {
                    DXRT_LOG_ERR("sampling_rate must be > 0, ignoring");
                } else {
                    m_sampling_rate = val;
                }
            }
        } else if (p.name == PARAM_NUM_CHANNELS) {
            auto value = p.value.parse<uint32_t>();
            if (value.is_some()) {
                auto val = value.get_unsafe();
                if (val == 0 || val > MAX_CHANNELS) {
                    DXRT_LOG_ERR(
                        "num_channels %u out of range [1, %u], ignoring", val, MAX_CHANNELS
                    );
                } else {
                    m_num_channels = val;
                }
            }
        } else if (p.name == PARAM_CHANNEL_MAP) {
            channel_map_value = atl::StringView(p.value);
        }
    }
    if (m_num_channels > MAX_CHANNELS) {
        DXRT_LOG_WRN("num_channels %lu exceeds maximum %u; clamping", m_num_channels, MAX_CHANNELS);
        m_num_channels = MAX_CHANNELS;
    }
    if (channel_map_value.is_some() && !parse_channel_map(channel_map_value.get_unsafe())) {
        DXRT_LOG_ERR("Ignoring invalid channel_map; using default channel wiring");
    }
    if (!m_has_channel_map) {
        uint32_t requested_channels = m_num_channels;
        parse_channel_map(DEFAULT_CHANNEL_MAP);
        if (requested_channels > m_num_channels) {
            m_num_channels = requested_channels;
        }
        for (uint32_t i = 2; i < m_num_channels && i < MAX_CHANNELS; i++) {
            m_channel_ainp[i] = static_cast<uint8_t>(2 * i);
            m_channel_ainm[i] = static_cast<uint8_t>(2 * i + 1);
        }
    }

    const uint32_t odr_ticks =
        m_sampling_rate <= ADC_ACQ_TIME_MAX ? m_sampling_rate : ADC_ACQ_TIME_MAX;
    auto acq_time = static_cast<uint16_t>(ADC_ACQ_TIME(ADC_ACQ_TIME_TICKS, odr_ticks));
    int ret = ad7124_setup_channels(acq_time, m_num_channels, m_channel_ainp, m_channel_ainm);
    if (ret) {
        return false;
    }

    BufferConfig buffer_cfg_input =
        BufferConfig::interleaved<int32_t>(m_buffer_size, m_num_channels);
    BufferConfig buffer_cfg_output =
        BufferConfig::deinterleaved<int32_t>(m_buffer_size, m_num_channels);
    m_input = atl::make_rc<Buffer>(buffer_cfg_input);
    m_output = atl::make_rc<Buffer>(buffer_cfg_output);
    m_backpressure_buffer = atl::make_rc<Buffer>(buffer_cfg_output);

    m_callback_ctx.buffer = m_input.get();
    m_callback_ctx.backpressure = m_backpressure_buffer.get();
    m_callback_ctx.write_idx = &m_write_index;
    m_callback_ctx.num_channels = m_num_channels;
    m_callback_ctx.current_ch = 0;
    m_write_index = 0;
    uint32_t fill_ms = (m_buffer_size * m_num_channels * 1000 + m_sampling_rate - 1)
        / m_sampling_rate; // timeout for semaphore
    m_buf_fill_timeout_ms = fill_ms + 2; // add 2ms safety margin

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
    atl::Option<ChannelIndex> /*ch_index*/
)
{
    if (name == PARAM_SAMPLING_RATE) {
        auto v = value.parse<uint32_t>();
        if (!v.is_some() || v.get_unsafe() == 0) {
            DXRT_LOG_ERR("Invalid sampling_rate: must be > 0");
            return;
        }
        m_sampling_rate = v.get_unsafe();
        if (m_input == nullptr) {
            return;
        }
        const uint32_t odr_ticks =
            m_sampling_rate <= ADC_ACQ_TIME_MAX ? m_sampling_rate : ADC_ACQ_TIME_MAX;
        auto acq_time = static_cast<uint16_t>(ADC_ACQ_TIME(ADC_ACQ_TIME_TICKS, odr_ticks));
        ad7124_irq_configure(false);
        struct k_work_sync sync;
        k_work_cancel_sync(&m_callback_ctx.work, &sync);
        ad7124_setup_channels(acq_time, m_num_channels, m_channel_ainp, m_channel_ainm);
        uint32_t fill_ms =
            (m_buffer_size * m_num_channels * 1000 + m_sampling_rate - 1) / m_sampling_rate;
        m_buf_fill_timeout_ms = fill_ms + 2;
        ad7124_irq_configure(true);
    } else if (name == PARAM_BUFFER_SIZE) {
        auto v = value.parse<uint32_t>();
        if (!v.is_some() || v.get_unsafe() == 0) {
            DXRT_LOG_ERR("Invalid buffer_size: must be > 0");
            return;
        }
        m_buffer_size = v.get_unsafe();
        if (m_input == nullptr) {
            return;
        }
        ad7124_irq_configure(false);
        struct k_work_sync sync;
        k_work_cancel_sync(&m_callback_ctx.work, &sync);
        BufferConfig input_cfg = BufferConfig::interleaved<int32_t>(m_buffer_size, m_num_channels);
        BufferConfig output_cfg =
            BufferConfig::deinterleaved<int32_t>(m_buffer_size, m_num_channels);
        m_input = atl::make_rc<Buffer>(input_cfg);
        m_output = atl::make_rc<Buffer>(output_cfg);
        m_backpressure_buffer = atl::make_rc<Buffer>(output_cfg);
        m_callback_ctx.buffer = m_input.get();
        m_callback_ctx.backpressure = m_backpressure_buffer.get();
        m_write_index = 0;
        m_callback_ctx.current_ch = 0;
        uint32_t fill_ms =
            (m_buffer_size * m_num_channels * 1000 + m_sampling_rate - 1) / m_sampling_rate;
        m_buf_fill_timeout_ms = fill_ms + 2;
        m_callback_ctx.buf_ready.take(0);
        ad7124_irq_configure(true);
    } else if (name == PARAM_CHANNEL_MAP) {
        if (m_input == nullptr) {
            return;
        }
        uint32_t prev_channels = m_num_channels;
        atl::String prev_channel_map = m_channel_map;
        uint8_t prev_ainp[MAX_CHANNELS];
        uint8_t prev_ainm[MAX_CHANNELS];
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
        if (m_num_channels != prev_channels) {
            DXRT_LOG_ERR(
                "channel_map entry count (%lu) does not match configured channels (%lu); ignoring",
                m_num_channels,
                prev_channels
            );
            m_num_channels = prev_channels;
            memcpy(m_channel_ainp, prev_ainp, sizeof(m_channel_ainp));
            memcpy(m_channel_ainm, prev_ainm, sizeof(m_channel_ainm));
            m_channel_map = atl::move(prev_channel_map);
            m_has_channel_map = true;
            return;
        }
        const uint32_t odr_ticks =
            m_sampling_rate <= ADC_ACQ_TIME_MAX ? m_sampling_rate : ADC_ACQ_TIME_MAX;
        auto acq_time = static_cast<uint16_t>(ADC_ACQ_TIME(ADC_ACQ_TIME_TICKS, odr_ticks));
        ad7124_irq_configure(false);
        struct k_work_sync sync;
        k_work_cancel_sync(&m_callback_ctx.work, &sync);
        ad7124_setup_channels(acq_time, m_num_channels, m_channel_ainp, m_channel_ainm);
        m_write_index = 0;
        m_callback_ctx.current_ch = 0;
        m_callback_ctx.buf_ready.take(0);
        ad7124_irq_configure(true);
    }
}

void AD7124Node::start()
{
    ad7124_irq_configure(true);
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
        if (m_callback_ctx.buf_ready.take(m_buf_fill_timeout_ms)) {
            m_output->swap(*m_backpressure_buffer);
        }
    }
}

void AD7124Node::poll()
{
    consume();
}

void AD7124Node::stop() {}

void AD7124Node::pause()
{
    ad7124_irq_configure(false);
}

void AD7124Node::resume()
{
    ad7124_irq_configure(true);
}


#endif
