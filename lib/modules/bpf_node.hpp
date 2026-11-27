/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/cmath.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

class BPFNode : public Node
{
public:
    static constexpr atl::StringView PARAM_LOWER_FREQ = "bpf_lower_freq";
    static constexpr atl::StringView PARAM_UPPER_FREQ = "bpf_upper_freq";

    BPFNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    ~BPFNode() override = default;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;

    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;

    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    void poll() override;

private:
    void process_filter(int32_t* out, uint32_t input_data_size, ChannelIndex ch_index);

    // Normalize input samples to [-1, 1] based on the 32-bit integer range
    static constexpr float NORM = 1.0f / atl::powf(2.0f, 31.0f);

    float m_sampleRate = 19200.0f / 5.0f;
    float m_upperFreq = 100.0f;
    float m_lowerFreq = 200.0f;
    float m_lastUpperFreq = 0.0f;
    float m_lastLowerFreq = 0.0f;

    // Filter parameters
    float f0{}, bw{}, q{}, omega{}, alpha{};
    float b0{}, b1{}, b2{}, a0{}, a1{}, a2{};
    float B0{}, B1{}, B2{}, A1{}, A2{};

    // Previous inputs and outputs
    atl::Vector<float> x1, x2, y1, y2;
};

} // namespace ADI::dxrt
