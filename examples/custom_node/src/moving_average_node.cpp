/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "moving_average_node.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(moving_average_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

MovingAverageNode::MovingAverageNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

bool MovingAverageNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    if (input == nullptr || !input->get_cfg().is_floating_point
        || input->get_cfg().element_size != sizeof(float)) {
        DXRT_LOG_ERR("MovingAverageNode requires a float input buffer");
        return false;
    }

    for (const auto& param : params) {
        if (!apply_parameter(param.name, param.value)) {
            return false;
        }
    }

    m_input = atl::move(input);
    m_output = atl::make_rc<Buffer>(m_input->get_cfg());
    return true;
}

void MovingAverageNode::start()
{
    m_history.clear();
    m_write_pos.clear();
    m_history.resize(m_input->channels());
    m_write_pos.resize(m_input->channels(), 0);
    for (auto& channel : m_history) {
        channel.resize(m_window_size, 0.0f);
    }
}

void MovingAverageNode::poll()
{
    if (m_input == nullptr || m_output == nullptr) {
        return;
    }
    if (m_input->is_empty() || m_output->is_filled()) {
        return;
    }
    if (m_history.empty()) {
        DXRT_LOG_ERR("MovingAverageNode must be started before processing");
        return;
    }

    for (uint32_t ch = 0; ch < m_input->channels(); ++ch) {
        auto input = m_input->channel_begin<float>(ch);
        auto output = m_output->channel_begin<float>(ch);
        for (uint32_t i = 0; i < m_input->elements_per_channel(); ++i) {
            m_history[ch][m_write_pos[ch]] = input[i];
            m_write_pos[ch] = (m_write_pos[ch] + 1) % m_window_size;

            float sum = 0.0f;
            for (float sample : m_history[ch]) {
                sum += sample;
            }
            output[i] = sum / static_cast<float>(m_window_size);
        }
    }

    m_input->mark_empty();
    m_output->mark_filled();
}

void MovingAverageNode::stop()
{
    m_history.clear();
    m_write_pos.clear();
}

atl::Span<const DynamicParameter> MovingAverageNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_WINDOW_SIZE, .shared = DynamicParameterType::PerNode},
    };
    return params;
}

atl::String MovingAverageNode::get_param(atl::StringView name, ChannelIndex) const
{
    if (name == PARAM_WINDOW_SIZE) {
        return atl::String::from(m_window_size);
    }
    DXRT_LOG_ERR("Unknown moving-average parameter");
    return {};
}

void MovingAverageNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex>
)
{
    apply_parameter(name, value);
}

bool MovingAverageNode::apply_parameter(atl::StringView name, atl::StringView value)
{
    if (name != PARAM_WINDOW_SIZE) {
        DXRT_LOG_ERR("Unknown moving-average parameter");
        return false;
    }
    const auto parsed = value.parse<uint32_t>();
    if (parsed.is_none() || parsed.get_unsafe() < 1 || parsed.get_unsafe() > 1024) {
        DXRT_LOG_ERR("window-size must be an integer in [1, 1024]");
        return false;
    }
    m_window_size = parsed.get_unsafe();
    if (!m_history.empty()) {
        start();
    }
    return true;
}
