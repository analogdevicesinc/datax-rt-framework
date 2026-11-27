/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <zephyr/kernel.h>

#include "alif/modules/zephyr/micronet/micronet_classifier.hpp"
#include "atl/string.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Keyword spotter for the tap segment, which holds a single node, so this one runs the MFCC, the
// model and the decision. Every 60 ms it classifies the last second; a word scoring at least
// "threshold" is logged, and "keyword" also lights the LED. Each tap restarts it from silence.
class KwsNode : public Node
{
public:
    KwsNode(NodeId id, atl::String name);
    ~KwsNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        static constexpr DynamicParameter params[] = {
            MicroNetClassifier::PARAMS[0],
            MicroNetClassifier::PARAMS[1],
            MicroNetClassifier::PARAMS[2],
            MicroNetClassifier::PARAMS[3],
            {.name = "keyword"},
            {.name = "threshold"},
        };
        return params;
    }

private:
    // 60 ms
    static constexpr uint32_t STEP_FRAMES = 3;
    static constexpr uint32_t KEYWORD_LED_MS = 1500;
    static constexpr float DEFAULT_THRESHOLD = 0.7F;

    void run_step();

    MicroNetClassifier m_classifier;
    uint32_t m_keyword;
    float m_threshold{DEFAULT_THRESHOLD};
    uint32_t m_pending_frames{0};
    uint32_t m_steps{0};
    // So a word spanning several windows is logged once
    uint32_t m_last_word;
    float m_peak{0.0F};
    k_timer m_led_timer{};
};

} // namespace ADI::dxrt
