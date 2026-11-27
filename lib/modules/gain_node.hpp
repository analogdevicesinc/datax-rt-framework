/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "core/node.hpp"

namespace ADI::dxrt {

class Buffer;

class GainNode : public Node
{
public:
    static constexpr atl::StringView PARAM_SCALE_LINEAR = "scale_linear";
    static constexpr size_t NUM_CHANNELS_MAX = 32;

    GainNode(NodeId id, atl::String name);
    ~GainNode() override = default;

    // Parameter interface
    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    // Lifecycle methods
    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

protected:
    void set_scale(atl::StringView value, atl::Option<ChannelIndex> ch_index);

    // Scale configuration per channel
    atl::Vector<float> m_scale;
};

} // namespace ADI::dxrt
