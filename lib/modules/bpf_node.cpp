/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/bpf_node.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(bpf_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

bool BPFNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_input = atl::move(input);

    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    const auto& buf_cfg = m_input->get_cfg();

    x1.resize(buf_cfg.channels_count);
    x2.resize(buf_cfg.channels_count);
    y1.resize(buf_cfg.channels_count);
    y2.resize(buf_cfg.channels_count);

    auto cfg = m_input->get_cfg();
    cfg.layout = BufferLayout::Deinterleaved;
    m_output = atl::make_rc<Buffer>(cfg);

    return true;
}

atl::Span<const DynamicParameter> BPFNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_LOWER_FREQ},
        {.name = PARAM_UPPER_FREQ},
    };

    return params;
}

atl::String BPFNode::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_LOWER_FREQ) {
        return atl::String::from(m_lowerFreq);
    }
    if (name == PARAM_UPPER_FREQ) {
        return atl::String::from(m_upperFreq);
    }
    return {};
}

void BPFNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    if (name == PARAM_LOWER_FREQ) {
        m_lowerFreq = value.parse<float>().get_or_default();
    } else if (name == PARAM_UPPER_FREQ) {
        m_upperFreq = value.parse<float>().get_or_default();
    }
}

void BPFNode::process_filter(int32_t* out, uint32_t input_data_size, ChannelIndex ch_index)
{
    for (size_t i = 0; i < input_data_size; i++) {
        float x = static_cast<float>(out[i]) * NORM;
        float y =
            B0 * x + B1 * x1[ch_index] + B2 * x2[ch_index] - A1 * y1[ch_index] - A2 * y2[ch_index];
        // Update buffers
        x2[ch_index] = x1[ch_index];
        x1[ch_index] = x;
        y2[ch_index] = y1[ch_index];
        y1[ch_index] = y;
        out[i] = static_cast<int32_t>(y / NORM);
    }
}

void BPFNode::poll()
{
    if (m_input == nullptr || m_output == nullptr) {
        return;
    }

    if (m_input->is_empty() || m_output->is_filled()) {
        return;
    }

    // Convert input to deinterleaved output (single copy)
    m_input->to_deinterleaved(*m_output);
    m_input->mark_empty();

    const uint32_t num_channels = m_output->channels();
    const uint32_t elem_count = m_output->elements_per_channel();

    if (m_upperFreq != m_lastUpperFreq || m_lowerFreq != m_lastLowerFreq) {
        for (size_t i = 0; i < num_channels; i++) {
            x1[i] = x2[i] = y1[i] = y2[i] = 0.0f;
        }
        m_lastUpperFreq = m_upperFreq;
        m_lastLowerFreq = m_lowerFreq;

        f0 = (m_upperFreq + m_lowerFreq) / 2;
        bw = (m_upperFreq - m_lowerFreq);
        q = f0 / bw;
        omega = 2.0F * atl::PI * f0 / (m_sampleRate / static_cast<float>(num_channels));
        alpha = atl::sinf(omega) / (2.0f * q);
        b0 = alpha;
        b1 = 0.0F;
        b2 = -alpha;
        a0 = 1.0f + alpha;
        a1 = -2.0f * atl::cosf(omega);
        a2 = 1.0f - alpha;

        // Normalize coefficients
        B0 = b0 / a0;
        B1 = b1 / a0;
        B2 = b2 / a0;
        A1 = a1 / a0;
        A2 = a2 / a0;

        DXRT_LOG_INF(
            "freq_low=%.2f freq_high=%.2f f0=%.2f q=%.2f",
            static_cast<double>(m_lowerFreq),
            static_cast<double>(m_upperFreq),
            static_cast<double>(f0),
            static_cast<double>(q)
        );
    }

    // Process directly on deinterleaved buffer data (no temp allocations)
    for (uint32_t ch = 0; ch < num_channels; ch++) {
        auto* ch_data = m_output->channel_data<int32_t>(ch);
        process_filter(ch_data, elem_count, static_cast<ChannelIndex>(ch));
    }

    m_output->mark_filled();
}
