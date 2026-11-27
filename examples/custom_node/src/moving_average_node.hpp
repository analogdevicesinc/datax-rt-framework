/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "core/node.hpp"

namespace ADI::dxrt {

class MovingAverageNode : public Node
{
public:
    static constexpr atl::StringView PARAM_WINDOW_SIZE = "window-size";

    MovingAverageNode(NodeId id, atl::String name);

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void start() override;
    void poll() override;
    void stop() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

private:
    bool apply_parameter(atl::StringView name, atl::StringView value);

    uint32_t m_window_size{4};
    atl::Vector<atl::Vector<float>> m_history;
    atl::Vector<uint32_t> m_write_pos;
};

} // namespace ADI::dxrt
