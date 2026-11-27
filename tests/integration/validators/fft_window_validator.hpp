/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "integration/validator_node.hpp"

namespace ADI::dxrt {

class FFTWindowValidator : public ValidatorBase
{
public:
    struct WindowProperties
    {
        float max_high_freq_energy_fraction;
        float max_sidelobe_ratio;
        uint32_t main_lobe_half_width;
    };

    explicit FFTWindowValidator(const atl::String& window_type) : m_window_type(window_type)
    {
        m_props = get_properties(window_type);
    }

    ValidatorResult validate(RcBuffer buffer) override
    {
        ValidatorResult result;
        result.passed = true;
        result.description = atl::String("FFTWindowValidator(") + m_window_type + ")";

        if (buffer == nullptr || buffer->elements_per_channel() < 4) {
            result.passed = false;
            result.details = "Buffer is null or too small";
            return result;
        }

        auto it = buffer->channel_begin<float>(0);
        uint32_t num_bins = buffer->elements_per_channel();
        uint32_t half = num_bins / 2;

        float peak_mag = it[0];
        uint32_t peak_bin = 0;
        float total_energy = 0.0f;
        float high_freq_energy = 0.0f;

        // 1. Scan for peak and sum energy
        for (uint32_t i = 0; i < num_bins; ++i) {
            float e = it[i] * it[i];
            total_energy += e;

            // FIX: Include the exact half-point (Nyquist) in high frequencies
            if (i >= half) {
                high_freq_energy += e;
            }
            if (it[i] > peak_mag) {
                peak_mag = it[i];
                peak_bin = i;
            }
        }

        float high_freq_fraction = (total_energy > 1e-20f) ? high_freq_energy / total_energy : 0.0f;

        // 2. Find max sidelobe with safe exclusion zone boundaries
        float max_sidelobe = 0.0f;

        uint32_t lobe_lo = (peak_bin >= m_props.main_lobe_half_width)
            ? peak_bin - m_props.main_lobe_half_width
            : 0;

        uint32_t lobe_hi = (peak_bin + m_props.main_lobe_half_width < num_bins)
            ? peak_bin + m_props.main_lobe_half_width
            : num_bins - 1;

        for (uint32_t i = 0; i < num_bins; ++i) {
            if ((i < lobe_lo || i > lobe_hi) && it[i] > max_sidelobe) {
                max_sidelobe = it[i];
            }
        }

        // 3. Compute linear ratio
        float sidelobe_ratio = (peak_mag > 1e-20f) ? max_sidelobe / peak_mag : 0.0f;

        // Store metrics
        result.metrics.insert("high_freq_energy_fraction", high_freq_fraction);
        result.metrics.insert("sidelobe_ratio", sidelobe_ratio);
        result.metrics.insert("peak_bin", static_cast<float>(peak_bin));
        result.metrics.insert("peak_magnitude", peak_mag);
        result.metrics.insert("total_energy", total_energy);

        // 4. Validate thresholds
        if (high_freq_fraction > m_props.max_high_freq_energy_fraction) {
            result.passed = false;
            result.details = atl::String("High-freq energy fraction ")
                + atl::String::from(high_freq_fraction) + " exceeds threshold "
                + atl::String::from(m_props.max_high_freq_energy_fraction) + " for window type "
                + m_window_type;
            return result;
        }

        if (m_props.max_sidelobe_ratio > 0.0f && sidelobe_ratio > m_props.max_sidelobe_ratio) {
            result.passed = false;
            result.details = atl::String("Sidelobe ratio ") + atl::String::from(sidelobe_ratio)
                + " exceeds threshold " + atl::String::from(m_props.max_sidelobe_ratio)
                + " for window type " + m_window_type;
            return result;
        }

        return result;
    }

    [[nodiscard]] atl::String get_name() const override { return "FFTWindowValidator"; }

    [[nodiscard]] atl::String get_description() const override
    {
        return atl::String("Validates FFT spectral properties for window: ") + m_window_type;
    }

private:
    static WindowProperties get_properties(const atl::String& window_type)
    {
        // Thresholds measured against centered-impulse FFT magnitude spectrum.
        // Rectangular: flat spectrum, energy split ~50/50 between halves
        if (window_type == "rectangular") {
            return {
                .max_high_freq_energy_fraction = 1e-6f,
                .max_sidelobe_ratio = 0.22f,
                .main_lobe_half_width = 1
            };
        }
        // Hanning: main lobe wider, sidelobes suppressed ~32 dB
        if (window_type == "hanning") {
            return {
                .max_high_freq_energy_fraction = 1e-7f,
                .max_sidelobe_ratio = 0.03f,
                .main_lobe_half_width = 3
            };
        }
        // Hamming: similar to hanning but ~43 dB sidelobe suppression
        if (window_type == "hamming") {
            return {
                .max_high_freq_energy_fraction = 1e-4f,
                .max_sidelobe_ratio = 0.01f,
                .main_lobe_half_width = 3
            };
        }
        // Blackman: widest main lobe, ~58 dB sidelobe suppression
        if (window_type == "blackman") {
            return {
                .max_high_freq_energy_fraction = 0.35f,
                .max_sidelobe_ratio = 0.002f,
                .main_lobe_half_width = 4
            };
        }
        // Default: permissive thresholds for unknown windows
        return {
            .max_high_freq_energy_fraction = 0.60f,
            .max_sidelobe_ratio = 0.0f,
            .main_lobe_half_width = 2
        };
    }

    atl::String m_window_type;
    WindowProperties m_props;
};

} // namespace ADI::dxrt
