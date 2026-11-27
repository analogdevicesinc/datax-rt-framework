/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class FFTDCDominanceValidator : public ValidatorBase
{
public:
    FFTDCDominanceValidator(float snr_threshold = 100.0f, float min_dc_magnitude = 0.1f) :
        m_snr_threshold(snr_threshold),
        m_min_dc_magnitude(min_dc_magnitude)
    {
    }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "FFTDCDominanceValidator";

        if (buffer == nullptr || buffer->elements_per_channel() < 2) {
            result.passed = false;
            result.details = "Buffer is null or too small";
            return result;
        }

        auto it = buffer->channel_begin<float>(0);
        uint32_t num_bins = buffer->elements_per_channel();

        float dc_magnitude = it[0];
        result.metrics.insert("dc_magnitude", dc_magnitude);

        if (dc_magnitude <= m_min_dc_magnitude) {
            result.passed = false;
            result.details =
                atl::String("DC magnitude too low: ") + atl::String::from(dc_magnitude);
            return result;
        }

        float noise_energy = 0.0f;
        for (uint32_t i = 1; i < num_bins; ++i) {
            noise_energy += it[i];
        }

        constexpr float EPSILON = 1e-10f;
        float snr = dc_magnitude / (noise_energy + EPSILON);

        result.metrics.insert("noise_energy", noise_energy);
        result.metrics.insert("snr", snr);

        if (snr < m_snr_threshold) {
            result.passed = false;
            result.details = atl::String("DC SNR too low: ") + atl::String::from(snr)
                + ", threshold: " + atl::String::from(m_snr_threshold);
            return result;
        }

        for (uint32_t i = 1; i < num_bins; ++i) {
            if (it[i] >= dc_magnitude * 0.01f) {
                result.passed = false;
                result.details = atl::String("Bin ") + atl::String::from(i)
                    + " has significant energy relative to DC";
                return result;
            }
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "FFTDCDominanceValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Validates DC dominance, SNR threshold=")
            + atl::String::from(m_snr_threshold);
    }

private:
    float m_snr_threshold;
    float m_min_dc_magnitude;
};

} // namespace ADI::dxrt
