/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class DataComparisonValidator : public ValidatorBase
{
public:
    explicit DataComparisonValidator(float tolerance = 0.0001f) : m_tolerance(tolerance) {}

    void set_reference(RcBuffer ref) { m_reference = atl::move(ref); }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "DataComparisonValidator";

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

        float max_abs_diff = 0.0f;
        float sum_abs_diff = 0.0f;
        uint32_t mismatched = 0;
        uint32_t total = 0;

        for (uint32_t ch = 0; ch < buffer->channels(); ++ch) {
            auto out_it = buffer->channel_begin<float>(ch);
            auto ref_it = m_reference->channel_begin<float>(ch);
            for (uint32_t i = 0; i < buffer->elements_per_channel(); ++i) {
                float diff = out_it[i] - ref_it[i];
                if (diff < 0.0f) {
                    diff = -diff;
                }

                sum_abs_diff += diff;
                ++total;

                if (diff > max_abs_diff) {
                    max_abs_diff = diff;
                }
                if (diff > m_tolerance) {
                    ++mismatched;
                }
            }
        }

        float mean_abs_diff = (total > 0) ? sum_abs_diff / static_cast<float>(total) : 0.0f;

        result.metrics.insert("max_abs_diff", max_abs_diff);
        result.metrics.insert("mean_abs_diff", mean_abs_diff);
        result.metrics.insert("mismatched_samples", static_cast<float>(mismatched));
        result.metrics.insert("total_samples", static_cast<float>(total));

        if (mismatched > 0) {
            result.passed = false;
            result.details = atl::String("Data mismatch: ") + atl::String::from(mismatched)
                + " samples differ by more than " + atl::String::from(m_tolerance);
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "DataComparisonValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Compares buffer against reference, tolerance=")
            + atl::String::from(m_tolerance);
    }

private:
    float m_tolerance;
    RcBuffer m_reference;
};

} // namespace ADI::dxrt
