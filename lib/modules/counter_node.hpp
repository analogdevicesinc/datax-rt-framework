/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/string.hpp"
#include "atl/type_traits.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

/**
 * @brief Template-based counter/ramp signal generator node
 *
 * Generates a linear ramp (linspace) signal from min_value to max_value
 * across num_samples for each channel.
 *
 * @tparam SampleType The numeric type for samples (must be arithmetic)
 */
template<typename SampleType = uint32_t>
class CounterNode : public Node
{
    static_assert(
        atl::is_arithmetic_v<SampleType>,
        "CounterNode: SampleType must be an arithmetic type"
    );

public:
    static constexpr atl::StringView PARAM_MIN_VALUE = "min_value";
    static constexpr atl::StringView PARAM_MAX_VALUE = "max_value";
    static constexpr atl::StringView PARAM_OFFSET = "offset";
    static constexpr atl::StringView PARAM_NUM_SAMPLES = "num_samples";

    // Default values
    static constexpr SampleType DEFAULT_MIN_VALUE = static_cast<SampleType>(0);
    static constexpr SampleType DEFAULT_MAX_VALUE = static_cast<SampleType>(1024);
    static constexpr SampleType DEFAULT_OFFSET = static_cast<SampleType>(0);
    static constexpr uint32_t DEFAULT_NUM_SAMPLES = 256;
    static constexpr uint32_t DEFAULT_NUM_CHANNELS = 1;

    CounterNode(NodeId id, atl::String name);
    ~CounterNode() override = default;

    // Parameter interface
    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    // Getters
    [[nodiscard]] SampleType get_min_value() const { return m_min_value; }

    [[nodiscard]] SampleType get_max_value() const { return m_max_value; }

    [[nodiscard]] uint32_t get_num_samples() const { return m_num_samples; }

    [[nodiscard]] uint32_t get_num_channels() const { return m_num_channels; }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

protected:
    /**
     * @brief Generate ramp data for all channels
     */
    virtual void source();

private:
    DXRT_LOG_MODULE_USE(CounterNode);

    void configure_buffer();
    [[nodiscard]] bool needs_reconfigure() const;

    // Configuration parameters
    SampleType m_min_value{DEFAULT_MIN_VALUE};
    SampleType m_max_value{DEFAULT_MAX_VALUE};
    SampleType m_offset{DEFAULT_OFFSET};
    uint32_t m_num_samples{DEFAULT_NUM_SAMPLES};
    uint32_t m_num_channels{DEFAULT_NUM_CHANNELS};

    // Configured state tracking
    uint32_t m_configured_samples{0};
    uint32_t m_configured_channels{0};
};

template<typename SampleType>
CounterNode<SampleType>::CounterNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
}

template<typename SampleType>
atl::Span<const DynamicParameter> CounterNode<SampleType>::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_MIN_VALUE},
        {.name = PARAM_MAX_VALUE},
        {.name = PARAM_OFFSET},
        {.name = PARAM_NUM_SAMPLES},
    };

    return params;
}

template<typename SampleType>
atl::String CounterNode<SampleType>::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_MIN_VALUE) {
        return atl::String::from(m_min_value);
    }
    if (name == PARAM_MAX_VALUE) {
        return atl::String::from(m_max_value);
    }
    if (name == PARAM_OFFSET) {
        return atl::String::from(m_offset);
    }
    if (name == PARAM_NUM_SAMPLES) {
        return atl::String::from(m_num_samples);
    }
    return {};
}

template<typename SampleType>
void CounterNode<SampleType>::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    if (name == PARAM_MIN_VALUE) {
        if (auto parsed = value.parse<SampleType>(); parsed.is_some()) {
            m_min_value = parsed.get_unsafe();
        }
    } else if (name == PARAM_MAX_VALUE) {
        if (auto parsed = value.parse<SampleType>(); parsed.is_some()) {
            m_max_value = parsed.get_unsafe();
        }
    } else if (name == PARAM_OFFSET) {
        if (auto parsed = value.parse<SampleType>(); parsed.is_some()) {
            m_offset = parsed.get_unsafe();
        }
    } else if (name == PARAM_NUM_SAMPLES) {
        auto parsed = value.parse<uint32_t>();
        const bool valid = parsed.map([](uint32_t v) { return v > 0; }).get_or(false);
        if (valid) {
            m_num_samples = parsed.get_unsafe();
            configure_buffer();
        }
    }
}

template<typename SampleType>
bool CounterNode<SampleType>::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> params)
{
    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    if (needs_reconfigure()) {
        configure_buffer();
    }
    return true;
}

template<typename SampleType>
bool CounterNode<SampleType>::needs_reconfigure() const
{
    return m_num_samples != m_configured_samples;
}

template<typename SampleType>
void CounterNode<SampleType>::configure_buffer()
{
    m_output.reset();

    auto buf_cfg = BufferConfig::deinterleaved<SampleType>(m_num_samples, m_num_channels);

    m_output = atl::make_rc<Buffer>(buf_cfg);

    m_configured_samples = m_num_samples;
    m_configured_channels = m_num_channels;

    DXRT_LOG_DBG(
        "Configured: %u samples, %u channels",
        static_cast<unsigned>(m_num_samples),
        static_cast<unsigned>(m_num_channels)
    );
}

template<typename SampleType>
void CounterNode<SampleType>::source()
{
    const auto min_val = static_cast<SampleType>(m_min_value);
    const auto max_val = static_cast<SampleType>(m_max_value);
    const SampleType range = max_val - min_val;
    const uint32_t num_samples = m_output->elements_per_channel();
    const size_t divisor = (num_samples > 1) ? (num_samples - 1) : 1;

    Buffer* target_buf = (m_input != nullptr) ? m_input.get() : m_output.get();

    for (uint32_t ch = 0; ch < m_num_channels; ++ch) {
        auto* ch_data = target_buf->channel_data<SampleType>(ch);
        const bool count_down = (ch % 2 == 1);

        for (uint32_t i = 0; i < num_samples; ++i) {
            const uint32_t idx = count_down ? (num_samples - 1 - i) : i;

            if constexpr (atl::is_floating_point_v<SampleType>) {
                ch_data[i] = min_val
                    + (range * static_cast<SampleType>(idx)) / static_cast<SampleType>(divisor);
            } else {
                const int64_t scaled_value =
                    (static_cast<int64_t>(range) * static_cast<int64_t>(idx))
                    / static_cast<int64_t>(divisor);
                ch_data[i] = min_val + static_cast<SampleType>(scaled_value);
            }
        }
    }
}

template<typename SampleType>
void CounterNode<SampleType>::poll()
{
    if (needs_reconfigure()) {
        configure_buffer();
    }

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
