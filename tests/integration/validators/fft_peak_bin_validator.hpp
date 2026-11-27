/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class FFTPeakBinValidator : public ValidatorBase
{
public:
    FFTPeakBinValidator(uint32_t expected_bin, float neighbor_ratio = 2.0f) :
        m_expected_bin(expected_bin),
        m_neighbor_ratio(neighbor_ratio)
    {
    }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "FFTPeakBinValidator";

        if (buffer == nullptr || buffer->elements_per_channel() < 2) {
            result.passed = false;
            result.details = "Buffer is null or too small";
            return result;
        }

        for (uint32_t ch = 0; ch < buffer->channels(); ++ch) {
            auto it = buffer->channel_begin<float>(ch);
            uint32_t num_bins = buffer->elements_per_channel();

            uint32_t peak_bin = 0;
            float max_mag = it[0];
            for (uint32_t i = 1; i < num_bins; ++i) {
                if (it[i] > max_mag) {
                    max_mag = it[i];
                    peak_bin = i;
                }
            }

            result.metrics.insert("peak_bin", static_cast<float>(peak_bin));
            result.metrics.insert("peak_magnitude", max_mag);

            if (peak_bin != m_expected_bin) {
                result.passed = false;
                result.details = atl::String("Ch") + atl::String::from(ch) + ": peak at bin "
                    + atl::String::from(peak_bin) + ", expected "
                    + atl::String::from(m_expected_bin);
                return result;
            }

            if (peak_bin > 0 && peak_bin < num_bins - 1) {
                float left = it[peak_bin - 1];
                float right = it[peak_bin + 1];
                if (max_mag < left * m_neighbor_ratio) {
                    result.passed = false;
                    result.details = atl::String("Ch") + atl::String::from(ch)
                        + ": peak not dominant over left neighbor";
                    return result;
                }
                if (max_mag < right * m_neighbor_ratio) {
                    result.passed = false;
                    result.details = atl::String("Ch") + atl::String::from(ch)
                        + ": peak not dominant over right neighbor";
                    return result;
                }
            }
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "FFTPeakBinValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Validates FFT peak at bin ") + atl::String::from(m_expected_bin);
    }

private:
    uint32_t m_expected_bin;
    float m_neighbor_ratio;
};

} // namespace ADI::dxrt
