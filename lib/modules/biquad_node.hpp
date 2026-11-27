/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "core/node.hpp"
#include "modules/biquad.hpp"

namespace ADI::dxrt {

class Buffer;

struct BiquadNodeConfig
{
    // Node parameters
    float sample_rate = 8000.0f;
    float frequency = 0.0f;
    float freq_low = 0.0f; ///< BPF lower edge (0 = not set)
    float freq_high = 0.0f; ///< BPF upper edge (0 = not set)
    float q = 0.7071067811865476f;
    float gain_db = 0.0f;
    uint16_t num_sections = 1;
    Biquad::Type filter_type = Biquad::Type::LOWPASS;

    // Filter State
    atl::Vector<Biquad::Coefficients> sos_coeff; ///< SOS coefficients per section
    bool has_manual_coeffs = false;

    /// DF1 state: [channel][section]
    atl::Vector<atl::Vector<Biquad::DF1State>> df1_state;
};

/**
 * @brief Biquad filter node with multi-section cascade support
 *
 * Supports multiple filter types (lowpass, highpass, bandpass, notch,
 * peaking EQ, low/high shelf, allpass) with configurable number of
 * cascaded sections for steeper rolloff.
 *
 * Coefficient modes:
 *   1. Runtime design: coefficients computed based on the parameters and
 *      applied uniformly to all sections in the cascade.
 *   2. Manual SOS: sos_coefficients = "b0,b1,b2,a1,a2[;b0,b1,b2,a1,a2;...]"
 */
class BiquadNode : public Node
{
    using Config = BiquadNodeConfig;

public:
    static constexpr atl::StringView PARAM_FILTER_TYPE = "filter_type";
    static constexpr atl::StringView PARAM_FREQUENCY = "frequency";
    static constexpr atl::StringView PARAM_GAIN_DB = "gain_db";
    static constexpr atl::StringView PARAM_NUM_SECTIONS = "num_sections";
    static constexpr atl::StringView PARAM_Q = "q";
    static constexpr atl::StringView PARAM_SAMPLE_RATE = "sample_rate";
    static constexpr atl::StringView PARAM_SOS_COEFFICIENTS = "sos_coefficients";
    static constexpr atl::StringView PARAM_SOS_GAINS = "sos_gains";

    BiquadNode(NodeId id, atl::String name);

    ~BiquadNode() override;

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

    void poll() override;

    // Configuration getter
    [[nodiscard]] const Config& get_config() const { return m_config; }

protected:
    Config m_config;

private:
    void reset_state();
};

} // namespace ADI::dxrt
