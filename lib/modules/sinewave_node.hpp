/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/cmath.hpp"
#include "atl/string.hpp"
#include "atl/type_traits.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

/**
 * @brief Configuration parameters for sine wave generation
 */
template<typename SampleType>
struct SineWaveParamConfig
{
    // Waveform parameters
    float frequency{1.0f}; // [Hz]
    SampleType amplitude{1};
    SampleType offset{0};
    float phase{0.0f}; // [radians]

    // Buffer parameters
    float sample_rate{1000.0f}; // [Hz]
    uint32_t num_samples{1024}; // Samples per buffer
    uint32_t num_channels{2}; // Number of output channels
};

/**
 * @brief Template-based sine wave signal generator node
 *
 * Generates a sine wave signal with configurable frequency, amplitude,
 * offset, and phase.
 */
template<typename SampleType = float>
class SineWaveNode : public Node
{
    static_assert(
        atl::is_arithmetic_v<SampleType>,
        "SineWaveNode: SampleType must be an arithmetic type"
    );

public:
    using ParamConfig = SineWaveParamConfig<SampleType>;

    // Node parameters
    static constexpr const char* PARAM_FREQUENCY = "frequency";
    static constexpr const char* PARAM_AMPLITUDE = "amplitude";
    static constexpr const char* PARAM_OFFSET = "offset";
    static constexpr const char* PARAM_PHASE = "phase";
    static constexpr const char* PARAM_SAMPLE_RATE = "sample_rate";
    static constexpr const char* PARAM_NUM_SAMPLES = "num_samples";
    static constexpr const char* PARAM_NUM_CHANNELS = "num_channels";

    SineWaveNode(NodeId id, atl::String name);
    ~SineWaveNode() override = default;

    // Parameter interface
    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    // Lifecycle
    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    // Getters
    [[nodiscard]] float frequency() const { return m_param_cfg.frequency; }

    [[nodiscard]] SampleType amplitude() const { return m_param_cfg.amplitude; }

    [[nodiscard]] SampleType offset() const { return m_param_cfg.offset; }

    [[nodiscard]] float phase() const { return m_param_cfg.phase; }

    [[nodiscard]] float sample_rate() const { return m_param_cfg.sample_rate; }

    [[nodiscard]] uint32_t num_samples() const { return m_param_cfg.num_samples; }

    [[nodiscard]] uint32_t num_channels() const { return m_param_cfg.num_channels; }

    // Configuration access
    [[nodiscard]] const ParamConfig& get_config() const { return m_param_cfg; }

    void poll() override;

protected:
    /**
     * @brief Generate sine wave data for all channels
     *
     * Generates samples using: output[i] = amplitude * sin(2*PI*f*t + phase) + offset
     * where t = i / sample_rate
     *
     * For multi-channel output, each channel has a phase offset of (ch * PI/2)
     * to create quadrature signals.
     */
    virtual void source();

    // Node configuration parameters
    ParamConfig m_param_cfg;

private:
    DXRT_LOG_MODULE_USE(SineWaveNode);

    // Running phase accumulator for continuous waveform
    float m_current_phase{0.0f};
};

template<typename SampleType>
SineWaveNode<SampleType>::SineWaveNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    DXRT_LOG_INF("Created: %s (id=%u)", name.c_str(), static_cast<unsigned>(id));
}

template<typename SampleType>
atl::Span<const DynamicParameter> SineWaveNode<SampleType>::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_FREQUENCY},
        {.name = PARAM_AMPLITUDE},
        {.name = PARAM_OFFSET},
        {.name = PARAM_PHASE},
        {.name = PARAM_NUM_SAMPLES},
        {.name = PARAM_SAMPLE_RATE},
        {.name = PARAM_NUM_CHANNELS},
    };

    return params;
}

template<typename SampleType>
atl::String SineWaveNode<SampleType>::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_FREQUENCY) {
        return atl::String::from(m_param_cfg.frequency);
    }
    if (name == PARAM_AMPLITUDE) {
        return atl::String::from(m_param_cfg.amplitude);
    }
    if (name == PARAM_OFFSET) {
        return atl::String::from(m_param_cfg.offset);
    }
    if (name == PARAM_PHASE) {
        return atl::String::from(m_param_cfg.phase);
    }
    if (name == PARAM_NUM_SAMPLES) {
        return atl::String::from(m_param_cfg.num_samples);
    }
    if (name == PARAM_SAMPLE_RATE) {
        return atl::String::from(m_param_cfg.sample_rate);
    }
    if (name == PARAM_NUM_CHANNELS) {
        return atl::String::from(m_param_cfg.num_channels);
    }
    return {};
}

template<typename SampleType>
void SineWaveNode<SampleType>::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    if (name == PARAM_FREQUENCY) {
        auto parsed = value.parse<float>();
        const bool valid = parsed.map([](float v) { return v > 0.0f; }).get_or(false);
        if (valid) {
            m_param_cfg.frequency = parsed.get_unsafe();
        }
    } else if (name == PARAM_AMPLITUDE) {
        auto parsed = value.parse<SampleType>();
        if (parsed.is_some()) {
            m_param_cfg.amplitude = parsed.get_unsafe();
        }
    } else if (name == PARAM_OFFSET) {
        auto parsed = value.parse<SampleType>();
        if (parsed.is_some()) {
            m_param_cfg.offset = parsed.get_unsafe();
        }
    } else if (name == PARAM_PHASE) {
        auto parsed = value.parse<float>();
        if (parsed.is_some()) {
            m_param_cfg.phase = parsed.get_unsafe();
            m_current_phase = m_param_cfg.phase; // Reset phase accumulator
        }
    } else if (name == PARAM_NUM_SAMPLES) {
        auto parsed = value.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t v) { return v > 0; }).get_or(false);
        if (valid) {
            m_param_cfg.num_samples = parsed.get_unsafe();
        }
    } else if (name == PARAM_NUM_CHANNELS) {
        auto parsed = value.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t v) { return v > 0; }).get_or(false);
        if (valid) {
            m_param_cfg.num_channels = parsed.get_unsafe();
        }
    } else if (name == PARAM_SAMPLE_RATE) {
        auto parsed = value.parse<float>();
        const bool valid = parsed.map([](float v) { return v > 0.0f; }).get_or(false);
        if (valid) {
            m_param_cfg.sample_rate = parsed.get_unsafe();
        }
    }

    DXRT_LOG_DBG(
        "%.*s = %.*s",
        static_cast<int>(name.size()),
        name.data(),
        static_cast<int>(value.size()),
        value.data()
    );
}

template<typename SampleType>
bool SineWaveNode<SampleType>::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> params)
{
    // Process configuration parameters
    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    auto buf_cfg =
        BufferConfig::deinterleaved<SampleType>(m_param_cfg.num_samples, m_param_cfg.num_channels);
    m_output = atl::make_rc<Buffer>(buf_cfg);

    DXRT_LOG_INF(
        "freq=%.2f amp=%.2f fs=%.2f samples=%u channels=%u",
        static_cast<double>(m_param_cfg.frequency),
        static_cast<double>(m_param_cfg.amplitude),
        static_cast<double>(m_param_cfg.sample_rate),
        m_param_cfg.num_samples,
        m_param_cfg.num_channels
    );
    return true;
}

template<typename SampleType>
void SineWaveNode<SampleType>::source()
{
    const float f = m_param_cfg.frequency;
    const float fs = m_param_cfg.sample_rate;
    const uint32_t N = m_output->elements_per_channel();
    const uint32_t num_channels = m_output->channels();
    const SampleType amplitude = m_param_cfg.amplitude;
    const SampleType offset = m_param_cfg.offset;

    const float phase_increment = atl::TWO_PI * f / fs;

    constexpr float CHANNEL_PHASE_OFFSET = atl::HALF_PI;

    for (uint32_t ch = 0; ch < num_channels; ++ch) {
        auto* channel_data = m_output->channel_data<SampleType>(ch);

        // Each channel has a phase offset
        float channel_phase = m_current_phase + (static_cast<float>(ch) * CHANNEL_PHASE_OFFSET);

        for (uint32_t i = 0; i < N; ++i) {
            float sine_value = atl::sinf(channel_phase);

            if constexpr (atl::is_floating_point_v<SampleType>) {
                channel_data[i] = static_cast<SampleType>(sine_value) * amplitude + offset;
            } else {
                // For integer types: scale sine [-1, 1] to amplitude range
                // Use int64_t for intermediate calculation to avoid overflow
                auto scaled = static_cast<int64_t>(sine_value * static_cast<float>(amplitude));
                channel_data[i] = static_cast<SampleType>(scaled) + offset;
            }

            channel_phase += phase_increment;
        }

        DXRT_LOG_DBG("Output CH%u", ch);
        for (uint32_t i = 0; i < N; ++i) {
            DXRT_LOG_DBG("%.6f", static_cast<double>(channel_data[i]));
        }
    }

    // Update running phase for continuous waveform across buffers
    // Keep phase in [0, 2*PI) range to avoid floating point precision issues
    m_current_phase += phase_increment * static_cast<float>(N);
    while (m_current_phase >= atl::TWO_PI) {
        m_current_phase -= atl::TWO_PI;
    }
    while (m_current_phase < 0.0f) {
        m_current_phase += atl::TWO_PI;
    }
}

template<typename SampleType>
void SineWaveNode<SampleType>::poll()
{
    if (m_output == nullptr) {
        return;
    }

    if (m_output->is_filled()) {
        return;
    }

    source();
    m_output->mark_filled();
}

} // namespace ADI::dxrt
