/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "core/node.hpp"
#include "core/pipeline_manager.hpp"

namespace ADI::dxrt {

// Gates the keyword spotter on MicroNetVadNode's results: a window is speech when the model doesn't
// hear _silence_ and its peak is above "floor_dbfs". Speech taps `tapped` into the tap node;
// silence clears the tap.
class VadControlNode : public Node
{
public:
    VadControlNode(NodeId id, atl::String name, PipelineManager& pm, ChainId chain, NodeId tapped) :
        Node(id, atl::move(name)),
        m_pm(pm),
        m_chain(chain),
        m_tapped(tapped)
    {
    }

    ~VadControlNode() override = default;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        static constexpr DynamicParameter params[] = {
            {.name = "onset_frames"},
            {.name = "hangover_frames"},
            {.name = "floor_dbfs"},
        };
        return params;
    }

private:
    static constexpr uint32_t VAD_OUTPUT_SIZE = 2;
    static constexpr int32_t DEFAULT_FLOOR_DBFS = -55;
    static constexpr uint32_t DEFAULT_ONSET_FRAMES = 2;
    static constexpr uint32_t DEFAULT_HANGOVER_FRAMES = 10;
    static constexpr uint32_t PROGRESS_EVERY_N_FRAMES = 16;

    void set_listening(bool on);

    PipelineManager& m_pm;
    ChainId m_chain;
    NodeId m_tapped;
    uint32_t m_onset_frames{DEFAULT_ONSET_FRAMES};
    uint32_t m_hangover_frames{DEFAULT_HANGOVER_FRAMES};
    int32_t m_floor_dbfs{DEFAULT_FLOOR_DBFS};
    // Consecutive frames disagreeing with m_speech_active
    uint32_t m_pending_frames{0};
    uint32_t m_frames{0};
    uint32_t m_speech_frames_in_period{0};
    // For tuning floor_dbfs
    int32_t m_min_peak_in_period{0};
    int32_t m_max_peak_in_period{INT8_MIN};
    bool m_speech_active{false};
};

} // namespace ADI::dxrt
