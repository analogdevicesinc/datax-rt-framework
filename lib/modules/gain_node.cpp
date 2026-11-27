/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/gain_node.hpp"

#include "core/buffer.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(gain_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

GainNode::GainNode(NodeId node_id, atl::String name) : Node(node_id, atl::move(name))
{
    m_scale.resize(NUM_CHANNELS_MAX, 1.0f);
}

atl::Span<const DynamicParameter> GainNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_SCALE_LINEAR, .shared = DynamicParameterType::PerChannel},
    };

    return params;
}

atl::String GainNode::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_SCALE_LINEAR) {
        return atl::String::from(m_scale.at(ch_index).cloned().get_or(1.0F));
    }
    return {};
}

void GainNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    if (name == PARAM_SCALE_LINEAR) {
        set_scale(value, ch_index);
    }
}

bool GainNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }
    return Node::configure(atl::move(input), params);
}

void GainNode::poll()
{
    if (m_input == nullptr || m_output == nullptr) {
        return;
    }

    if (m_input->is_empty() || m_output->is_filled()) {
        return;
    }

    const auto& cfg = m_input->get_cfg();
    for (uint32_t ch = 0; ch < m_input->channels(); ch++) {
        if (!cfg.is_floating_point) {
            auto in_it = m_input->channel_begin<int32_t>(ch);
            auto out_it = m_output->channel_begin<int32_t>(ch);
            for (uint32_t i = 0; i < m_input->elements_per_channel(); i++) {
                auto scaled = static_cast<float>(in_it[i]) * m_scale[ch];
                scaled = atl::clamp(
                    scaled, static_cast<float>(INT32_MIN), static_cast<float>(INT32_MAX)
                );
                out_it[i] = static_cast<int32_t>(scaled);
            }
        } else if (cfg.element_size == sizeof(double)) {
            auto in_it = m_input->channel_begin<double>(ch);
            auto out_it = m_output->channel_begin<double>(ch);
            for (uint32_t i = 0; i < m_input->elements_per_channel(); i++) {
                out_it[i] = in_it[i] * static_cast<double>(m_scale[ch]);
            }
        } else {
            auto in_it = m_input->channel_begin<float>(ch);
            auto out_it = m_output->channel_begin<float>(ch);
            for (uint32_t i = 0; i < m_input->elements_per_channel(); i++) {
                out_it[i] = in_it[i] * m_scale[ch];
            }
        }
    }

    m_input->mark_empty();
    m_output->mark_filled();
}

void GainNode::set_scale(atl::StringView value, atl::Option<ChannelIndex> ch_index)
{
    auto parsed_scale = value.parse<float>().get_or(1.0F);
    DXRT_LOG_DBG("scale=%.4f", static_cast<double>(parsed_scale));

    if (ch_index.is_some()) {
        m_scale.at(ch_index.get_unsafe()).inspect_mut([&](auto& old_scale) {
            old_scale = parsed_scale;
        });
    } else {
        m_scale.fill(parsed_scale);
    }
}
