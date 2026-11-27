/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/cmath.hpp"
#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class SineWaveValidator : public ValidatorBase
{
public:
    SineWaveValidator(float expected_freq, float sample_rate, float tolerance_percent = 1.0f) :
        m_expected_freq(expected_freq),
        m_sample_rate(sample_rate),
        m_tolerance_fraction(tolerance_percent / 100.0f)
    {
    }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "SineWaveValidator";

        if (buffer == nullptr || buffer->elements_per_channel() < 4) {
            result.passed = false;
            result.details = "Buffer is null or too small for frequency analysis";
            return result;
        }

        auto it = buffer->channel_begin<float>(0);
        uint32_t num_samples = buffer->elements_per_channel();

        float min_val = it[0];
        float max_val = it[0];
        float sum = 0.0f;
        uint32_t zero_crossings = 0;

        for (uint32_t i = 0; i < num_samples; ++i) {
            float val = it[i];
            sum += val;
            if (val < min_val) {
                min_val = val;
            }
            if (val > max_val) {
                max_val = val;
            }
            if (i > 0) {
                float prev = it[i - 1];
                if ((prev >= 0.0f && val < 0.0f) || (prev < 0.0f && val >= 0.0f)) {
                    ++zero_crossings;
                }
            }
        }

        float dc_offset = sum / static_cast<float>(num_samples);
        float peak_amplitude = (max_val - min_val) / 2.0f;
        float duration = static_cast<float>(num_samples) / m_sample_rate;
        float detected_freq = static_cast<float>(zero_crossings) / (2.0f * duration);

        result.metrics.insert("detected_frequency", detected_freq);
        result.metrics.insert("expected_frequency", m_expected_freq);
        result.metrics.insert("peak_amplitude", peak_amplitude);
        result.metrics.insert("dc_offset", dc_offset);
        result.metrics.insert("zero_crossings", static_cast<float>(zero_crossings));

        float freq_error = detected_freq - m_expected_freq;
        if (freq_error < 0.0f) {
            freq_error = -freq_error;
        }
        float allowed_freq_error = m_expected_freq * m_tolerance_fraction;

        if (freq_error > allowed_freq_error) {
            result.passed = false;
            result.details = atl::String("Frequency mismatch: detected ")
                + atl::String::from(detected_freq) + " Hz, expected "
                + atl::String::from(m_expected_freq) + " Hz";
        }

        if (peak_amplitude < 0.01f) {
            result.passed = false;
            result.details =
                atl::String("Signal amplitude too low: ") + atl::String::from(peak_amplitude);
        }

        float pos_peak = max_val - dc_offset;
        float neg_peak = dc_offset - min_val;
        float asymmetry = pos_peak - neg_peak;
        if (asymmetry < 0.0f) {
            asymmetry = -asymmetry;
        }
        if (peak_amplitude > 0.01f && asymmetry / peak_amplitude > 0.1f) {
            result.passed = false;
            result.details =
                atl::String("Asymmetric signal: DC offset = ") + atl::String::from(dc_offset);
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "SineWaveValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Validates sine wave at ") + atl::String::from(m_expected_freq) + " Hz";
    }

private:
    float m_expected_freq;
    float m_sample_rate;
    float m_tolerance_fraction;
};

} // namespace ADI::dxrt
