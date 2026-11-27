/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file biquad.hpp
 * @brief Biquad filter types, coefficient storage, and design
 *
 * Coefficients are stored in normalized SOS format:
 *   [b0, b1, b2, 1, a1, a2] + gain (scale value)
 *
 * Reference: Audio EQ Cookbook by Robert Bristow-Johnson
 * https://webaudio.github.io/Audio-EQ-Cookbook/audio-eq-cookbook.html
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/cmath.hpp"
#include "atl/option.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"

namespace ADI::dxrt {

/**
 * @brief Biquad filter infrastructure
 */
struct Biquad
{
    /**
     * @brief Supported biquad filter types
     */
    enum class Type : uint8_t
    {
        LOWPASS, ///< Low-pass filter (LPF)
        HIGHPASS, ///< High-pass filter (HPF)
        BANDPASS_PEAK, ///< Bandpass filter (constant skirt gain, peak at Q)
        BANDPASS_0DB, ///< Bandpass filter (constant 0 dB peak gain)
        NOTCH, ///< Notch filter (band-reject)
        ALLPASS, ///< All-pass filter (phase shift only)
        PEAKING_EQ, ///< Peaking EQ (requires dB gain parameter)
        LOW_SHELF, ///< Low shelf filter (requires dB gain parameter)
        HIGH_SHELF ///< High shelf filter (requires dB gain parameter)
    };

    /**
     * @brief Convert string to filter type
     */
    static atl::Option<Type> type_from_string(const atl::StringView str)
    {
        if (str == "lowpass") {
            return Type::LOWPASS;
        }
        if (str == "highpass") {
            return Type::HIGHPASS;
        }
        if (str == "bandpass_peak") {
            return Type::BANDPASS_PEAK;
        }
        if (str == "bandpass_0db") {
            return Type::BANDPASS_0DB;
        }
        if (str == "notch") {
            return Type::NOTCH;
        }
        if (str == "allpass") {
            return Type::ALLPASS;
        }
        if (str == "peaking_eq") {
            return Type::PEAKING_EQ;
        }
        if (str == "low_shelf") {
            return Type::LOW_SHELF;
        }
        if (str == "high_shelf") {
            return Type::HIGH_SHELF;
        }

        return {};
    }

    /**
     * @brief Convert filter type to string
     */
    static atl::String type_to_string(Type type)
    {
        switch (type) {
            case Type::LOWPASS: return "lowpass";
            case Type::HIGHPASS: return "highpass";
            case Type::BANDPASS_PEAK: return "bandpass_peak";
            case Type::BANDPASS_0DB: return "bandpass_0db";
            case Type::NOTCH: return "notch";
            case Type::ALLPASS: return "allpass";
            case Type::PEAKING_EQ: return "peaking_eq";
            case Type::LOW_SHELF: return "low_shelf";
            case Type::HIGH_SHELF: return "high_shelf";
            default: return "unknown";
        }
    }

    /**
     * @brief Biquad filter coefficients in normalized SOS format
     *
     * Stores coefficients in the normalized form (a0=1):
     *   H(z) = gain * (b0 + b1*z^-1 + b2*z^-2) / (1 + a1*z^-1 + a2*z^-2)
     */
    struct Coefficients
    {
        float b0 = 0.0f;
        float b1 = 0.0f;
        float b2 = 0.0f;
        float a1 = 0.0f;
        float a2 = 0.0f;
        float gain = 1.0f;

        /**
         * @brief Check if coefficients represent a stable filter
         */
        [[nodiscard]] bool is_stable() const
        {
            float abs_a2 = (a2 >= 0.0f) ? a2 : -a2;
            float abs_a1 = (a1 >= 0.0f) ? a1 : -a1;
            return (abs_a2 < 1.0f) && (abs_a1 < 1.0f + a2);
        }

        /**
         * @brief DC gain H(z=1) = gain * (b0+b1+b2) / (1+a1+a2)
         */
        [[nodiscard]] float dc_gain() const
        {
            float den = 1.0f + a1 + a2;
            if (den == 0.0f) {
                return 0.0f;
            }
            return gain * (b0 + b1 + b2) / den;
        }

        /**
         * @brief Reset coefficients to unity passthrough
         */
        void set_passthrough()
        {
            b0 = 1.0f;
            b1 = 0.0f;
            b2 = 0.0f;
            a1 = 0.0f;
            a2 = 0.0f;
            gain = 1.0f;
        }

        /**
         * @brief Create from raw unnormalized 6-value format
         *
         * Normalizes by a0 so that the stored form has a0=1.
         */
        static Coefficients
        from_raw(float rb0, float rb1, float rb2, float ra0, float ra1, float ra2)
        {
            Coefficients c;
            if (ra0 != 0.0f) {
                float inv_a0 = 1.0f / ra0;
                c.b0 = rb0 * inv_a0;
                c.b1 = rb1 * inv_a0;
                c.b2 = rb2 * inv_a0;
                c.a1 = ra1 * inv_a0;
                c.a2 = ra2 * inv_a0;
            }
            c.gain = 1.0f;
            return c;
        }
    };

    /**
     * @brief Design parameters for biquad filters
     */
    struct DesignParams
    {
        float sample_rate; ///< Sample rate in Hz
        float frequency; ///< Center/cutoff frequency in Hz
        float q; ///< Q factor (quality factor)
        float gain_db = 0.0f; ///< Gain in dB (for peaking/shelving filters)

        /**
         * @brief Create bandpass design params from frequency range
         */
        static DesignParams from_frequency_range(float fs, float f_low, float f_high)
        {
            DesignParams params;
            params.sample_rate = fs;
            params.frequency = (f_high + f_low) / 2.0f;
            float bw = f_high - f_low;
            params.q = params.frequency / bw;
            params.gain_db = 0.0f;
            return params;
        }
    };

    /**
     * @brief Direct Form I delay line state for a single biquad section
     */
    struct DF1State
    {
        float x1 = 0.0f; ///< x[n-1]
        float x2 = 0.0f; ///< x[n-2]
        float y1 = 0.0f; ///< y[n-1]
        float y2 = 0.0f; ///< y[n-2]

        void reset() { x1 = x2 = y1 = y2 = 0.0f; }

        /**
         * @brief Process a single sample through this biquad section (DF1)
         * @param input Input sample
         * @param coeff Biquad coefficients (normalized, a0=1)
         * @return Filtered output sample
         *
         * Updates internal state after processing.
         */
        float process_sample(float input, const Coefficients& coeff)
        {
            float y = (coeff.b0 * coeff.gain) * input + (coeff.b1 * coeff.gain) * x1
                + (coeff.b2 * coeff.gain) * x2 - coeff.a1 * y1 - coeff.a2 * y2;

            x2 = x1;
            x1 = input;
            y2 = y1;
            y1 = y;

            return y;
        }

        /**
         * @brief Process a block of samples in-place through this biquad section
         * @param data Input/output buffer (modified in place)
         * @param N Number of samples
         * @param coeff Biquad coefficients (normalized, a0=1)
         */
        void process_block(float* data, size_t N, const Coefficients& coeff)
        {
            for (size_t i = 0; i < N; ++i) {
                data[i] = process_sample(data[i], coeff);
            }
        }
    };

    /**
     * @brief Calculate biquad coefficients for various filter types
     *
     * Returns normalized coefficients (a0=1, gain=1.0)
     *
     * @param type Filter type
     * @param params Design parameters
     * @return Normalized coefficients
     */
    static Coefficients design(Type type, const DesignParams& params)
    {
        const float omega = atl::TWO_PI * params.frequency / params.sample_rate;
        const float sin_omega = atl::sinf(omega);
        const float cos_omega = atl::cosf(omega);
        const float alpha = sin_omega / (2.0f * params.q);

        float A = 1.0f;
        if (type == Type::PEAKING_EQ || type == Type::LOW_SHELF || type == Type::HIGH_SHELF) {
            A = atl::powf(10.0f, params.gain_db / 40.0f);
        }

        // Compute raw (unnormalized) coefficients
        float rb0, rb1, rb2, ra0, ra1, ra2;

        switch (type) {
            case Type::LOWPASS:
                rb0 = (1.0f - cos_omega) / 2.0f;
                rb1 = 1.0f - cos_omega;
                rb2 = (1.0f - cos_omega) / 2.0f;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::HIGHPASS:
                rb0 = (1.0f + cos_omega) / 2.0f;
                rb1 = -(1.0f + cos_omega);
                rb2 = (1.0f + cos_omega) / 2.0f;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::BANDPASS_PEAK:
                rb0 = sin_omega / 2.0f;
                rb1 = 0.0f;
                rb2 = -sin_omega / 2.0f;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::BANDPASS_0DB:
                rb0 = alpha;
                rb1 = 0.0f;
                rb2 = -alpha;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::NOTCH:
                rb0 = 1.0f;
                rb1 = -2.0f * cos_omega;
                rb2 = 1.0f;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::ALLPASS:
                rb0 = 1.0f - alpha;
                rb1 = -2.0f * cos_omega;
                rb2 = 1.0f + alpha;
                ra0 = 1.0f + alpha;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha;
                break;

            case Type::PEAKING_EQ:
                rb0 = 1.0f + alpha * A;
                rb1 = -2.0f * cos_omega;
                rb2 = 1.0f - alpha * A;
                ra0 = 1.0f + alpha / A;
                ra1 = -2.0f * cos_omega;
                ra2 = 1.0f - alpha / A;
                break;

            case Type::LOW_SHELF: {
                float sqrt_A = atl::powf(A, 0.5f);
                float shelf_alpha = sin_omega / 2.0f
                    * atl::powf((A + 1.0f / A) * (1.0f / params.q - 1.0f) + 2.0f, 0.5f);
                rb0 = A * ((A + 1.0f) - (A - 1.0f) * cos_omega + 2.0f * sqrt_A * shelf_alpha);
                rb1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cos_omega);
                rb2 = A * ((A + 1.0f) - (A - 1.0f) * cos_omega - 2.0f * sqrt_A * shelf_alpha);
                ra0 = (A + 1.0f) + (A - 1.0f) * cos_omega + 2.0f * sqrt_A * shelf_alpha;
                ra1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cos_omega);
                ra2 = (A + 1.0f) + (A - 1.0f) * cos_omega - 2.0f * sqrt_A * shelf_alpha;
                break;
            }

            case Type::HIGH_SHELF: {
                float sqrt_A = atl::powf(A, 0.5f);
                float shelf_alpha = sin_omega / 2.0f
                    * atl::powf((A + 1.0f / A) * (1.0f / params.q - 1.0f) + 2.0f, 0.5f);
                rb0 = A * ((A + 1.0f) + (A - 1.0f) * cos_omega + 2.0f * sqrt_A * shelf_alpha);
                rb1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cos_omega);
                rb2 = A * ((A + 1.0f) + (A - 1.0f) * cos_omega - 2.0f * sqrt_A * shelf_alpha);
                ra0 = (A + 1.0f) - (A - 1.0f) * cos_omega + 2.0f * sqrt_A * shelf_alpha;
                ra1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cos_omega);
                ra2 = (A + 1.0f) - (A - 1.0f) * cos_omega - 2.0f * sqrt_A * shelf_alpha;
                break;
            }

            default: {
                Coefficients c;
                c.set_passthrough();
                return c;
            }
        }

        return Coefficients::from_raw(rb0, rb1, rb2, ra0, ra1, ra2);
    }
};

} // namespace ADI::dxrt
