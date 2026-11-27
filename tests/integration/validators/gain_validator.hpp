/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class GainValidator : public ValidatorBase
{
public:
    GainValidator(float expected_gain, float tolerance_percent = 1.0f) :
        m_expected_gain(expected_gain),
        m_tolerance_fraction(tolerance_percent / 100.0f)
    {
    }

    void set_reference(RcBuffer ref) { m_reference = atl::move(ref); }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "GainValidator";

        if (m_reference == nullptr) {
            result.passed = false;
            result.details = "No reference buffer set";
            return result;
        }

        if (buffer == nullptr || buffer->elements() == 0) {
            result.passed = false;
            result.details = "Buffer is null or empty";
            return result;
        }

        static constexpr float NEAR_ZERO = 1e-6f;
        float gain_sum = 0.0f;
        float max_deviation = 0.0f;
        uint32_t compared_count = 0;
        uint32_t out_of_tolerance = 0;

        for (uint32_t ch = 0; ch < buffer->channels(); ++ch) {
            auto out_it = buffer->channel_begin<float>(ch);
            auto ref_it = m_reference->channel_begin<float>(ch);
            for (uint32_t i = 0; i < buffer->elements_per_channel(); ++i) {
                float ref_val = ref_it[i];
                float out_val = out_it[i];

                if (ref_val > NEAR_ZERO || ref_val < -NEAR_ZERO) {
                    float actual_gain = out_val / ref_val;
                    float deviation = actual_gain - m_expected_gain;
                    if (deviation < 0.0f) {
                        deviation = -deviation;
                    }

                    gain_sum += actual_gain;
                    ++compared_count;

                    if (deviation > max_deviation) {
                        max_deviation = deviation;
                    }

                    float allowed = m_expected_gain * m_tolerance_fraction;
                    if (allowed < 0.0f) {
                        allowed = -allowed;
                    }
                    if (deviation > allowed) {
                        ++out_of_tolerance;
                    }
                }
            }
        }

        float actual_mean_gain =
            (compared_count > 0) ? gain_sum / static_cast<float>(compared_count) : 0.0f;

        result.metrics.insert("expected_gain", m_expected_gain);
        result.metrics.insert("actual_mean_gain", actual_mean_gain);
        result.metrics.insert("max_deviation", max_deviation);
        result.metrics.insert("samples_compared", static_cast<float>(compared_count));
        result.metrics.insert("samples_out_of_tolerance", static_cast<float>(out_of_tolerance));

        if (compared_count == 0) {
            result.passed = false;
            result.details = "No samples compared (all reference values near zero)";
        } else if (out_of_tolerance > 0) {
            result.passed = false;
            result.details = atl::String("Gain mismatch: expected ")
                + atl::String::from(m_expected_gain)
                + ", mean=" + atl::String::from(actual_mean_gain) + ", "
                + atl::String::from(out_of_tolerance) + " samples out of tolerance";
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "GainValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Validates gain scaling, expected=")
            + atl::String::from(m_expected_gain);
    }

private:
    float m_expected_gain;
    float m_tolerance_fraction;
    RcBuffer m_reference;
};

} // namespace ADI::dxrt
