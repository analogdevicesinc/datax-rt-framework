/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/map.hpp"
#include "core/buffer.hpp"
#include "core/node.hpp"

namespace ADI::dxrt::mocks {

/**
 * @brief Simple mock node for testing
 *
 * Tracks state transitions and provides controllable behavior.
 */
class MockNode : public Node
{
public:
    MockNode(NodeId id, const atl::String& name) : Node(id, name) {}

    MockNode(NodeId id, const atl::String& name, atl::Span<const DynamicParameter> params) :
        Node(id, name)
    {
        for (const auto& p : params) {
            m_dynamic_params.push_back(p);
            m_param_values[atl::String(p.name)] = "default";
        }
    }

    ~MockNode() override = default;

    void start() override { m_start_count++; }

    void stop() override { m_stop_count++; }

    void pause() override { m_pause_count++; }

    void resume() override { m_resume_count++; }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        for (const auto& p : params) {
            set_param(p.name, p.value, p.channel);
        }
        m_input = atl::move(input);
        if (m_input) {
            m_output = atl::make_rc<Buffer>(m_input->get_cfg());
        } else {
            m_output = atl::make_rc<Buffer>(BufferConfig::deinterleaved<uint32_t>(64, 4));
        }
        return true;
    }

    void poll() override
    {
        m_poll_count++;
        if (m_output) {
            m_output->mark_filled();
        }
    }

    RcBuffer get_output() override { return m_output; }

    RcBuffer get_input() override { return m_input; }

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        return {m_dynamic_params.data(), m_dynamic_params.size()};
    }

    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override
    {
        atl::String key = atl::String(name);
        if (ch_index > 0) {
            key = key + "_ch" + atl::String::from(ch_index);
        }
        auto it = m_param_values.find(key);
        if (it != m_param_values.end()) {
            return it->second;
        }
        auto base_it = m_param_values.find(atl::String(name));
        if (base_it != m_param_values.end()) {
            return base_it->second;
        }
        return {};
    }

    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override
    {
        atl::String key = atl::String(name);
        if (ch_index.is_some() && ch_index.get_unsafe() > 0) {
            key = key + "_ch" + atl::String::from(ch_index.get_unsafe());
        }
        m_param_values[key] = atl::String(value);
        m_set_param_count++;
    }

    // Test accessors
    [[nodiscard]] int start_count() const { return m_start_count; }

    [[nodiscard]] int stop_count() const { return m_stop_count; }

    [[nodiscard]] int pause_count() const { return m_pause_count; }

    [[nodiscard]] int resume_count() const { return m_resume_count; }

    [[nodiscard]] int poll_count() const { return m_poll_count; }

    [[nodiscard]] int set_param_count() const { return m_set_param_count; }

    void add_param_value(const atl::String& name, const atl::String& value)
    {
        m_param_values[name] = value;
    }

private:
    int m_start_count{0};
    int m_stop_count{0};
    int m_pause_count{0};
    int m_resume_count{0};
    int m_poll_count{0};
    int m_set_param_count{0};
    atl::Vector<DynamicParameter> m_dynamic_params;
    atl::Map<atl::String, atl::String> m_param_values;
};

} // namespace ADI::dxrt::mocks
