/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class BufferIntegrityValidator : public ValidatorBase
{
public:
    BufferIntegrityValidator(float min_value = -10.0f, float max_value = 10.0f) :
        m_min_value(min_value),
        m_max_value(max_value)
    {
    }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = "BufferIntegrityValidator";

        if (buffer == nullptr || buffer->data() == nullptr || buffer->elements() == 0) {
            result.passed = false;
            result.details = "Buffer is null or empty";
            return result;
        }

        uint32_t nan_count = 0;
        uint32_t inf_count = 0;
        uint32_t out_of_range_count = 0;
        float min_sample = m_max_value;
        float max_sample = m_min_value;
        const uint32_t total_elements = buffer->elements_per_channel() * buffer->channels();

        for (uint32_t ch = 0; ch < buffer->channels(); ++ch) {
            auto it = buffer->channel_begin<float>(ch);
            for (uint32_t i = 0; i < buffer->elements_per_channel(); ++i) {
                float val = it[i];

                // NaN: a NaN is never equal to itself
                if (val != val) { // NOLINT(misc-redundant-expression)
                    ++nan_count;
                    continue;
                }

                // Inf: check for extremely large magnitude
                if (val > 1e30f || val < -1e30f) {
                    ++inf_count;
                    continue;
                }

                if (val < min_sample) {
                    min_sample = val;
                }
                if (val > max_sample) {
                    max_sample = val;
                }

                if (val < m_min_value || val > m_max_value) {
                    ++out_of_range_count;
                }
            }
        }

        result.metrics.insert("sample_count", static_cast<float>(total_elements));
        result.metrics.insert("min_sample", min_sample);
        result.metrics.insert("max_sample", max_sample);
        result.metrics.insert("nan_count", static_cast<float>(nan_count));
        result.metrics.insert("inf_count", static_cast<float>(inf_count));
        result.metrics.insert("out_of_range_count", static_cast<float>(out_of_range_count));

        if (nan_count > 0) {
            result.passed = false;
            result.details = atl::String("NaN values detected: ") + atl::String::from(nan_count);
        } else if (inf_count > 0) {
            result.passed = false;
            result.details = atl::String("Inf values detected: ") + atl::String::from(inf_count);
        } else if (out_of_range_count > 0) {
            result.passed = false;
            result.details = atl::String("Values out of range [") + atl::String::from(m_min_value)
                + ", " + atl::String::from(m_max_value)
                + "]: " + atl::String::from(out_of_range_count);
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "BufferIntegrityValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Checks buffer integrity: NaN, Inf, range [")
            + atl::String::from(m_min_value) + ", " + atl::String::from(m_max_value) + "]";
    }

private:
    float m_min_value;
    float m_max_value;
};

} // namespace ADI::dxrt
