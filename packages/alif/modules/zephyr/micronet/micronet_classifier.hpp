/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "alif/modules/micronet/mfcc.hpp"
#include "alif/modules/zephyr/ethos_inference_node.hpp"
#include "atl/option.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// MFCC window plus a MicroNet model on this core's NPU, over a stream of 16 kHz float audio
class MicroNetClassifier
{
public:
    struct Result
    {
        uint32_t label;
        // Softmax probability
        float score;
    };

    static constexpr DynamicParameter PARAMS[] = {
        {.name = EthosInferenceNode::PARAM_MODEL},
        {.name = "input_scale"},
        {.name = "input_zp"},
        {.name = "output_scale"},
    };

    explicit MicroNetClassifier(NodeId id);

    // Loads the model on the first successful call; later calls only reread the parameters
    bool configure(atl::Span<const ParameterValue> params);

    void reset() { m_window.reset(); }

    uint32_t add_samples(const float* samples, uint32_t count)
    {
        return m_window.add_samples(samples, count);
    }

    [[nodiscard]] float peak() const { return m_window.peak(); }

    atl::Option<Result> classify();

    [[nodiscard]] uint32_t inference_us() const { return m_inference_us; }

private:
    MicroNetMfccWindow m_window;
    EthosInferenceNode m_model;
    RcBuffer m_model_input;
    float m_input_scale{1.0F};
    int32_t m_input_zp{0};
    float m_output_scale{1.0F};
    uint32_t m_inference_us{0};
};

} // namespace ADI::dxrt
