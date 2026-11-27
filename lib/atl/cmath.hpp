/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/utility.hpp"

namespace atl {

//==============================================================================
// Mathematical Constants
//==============================================================================

constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 6.28318530717958647692f;
constexpr float HALF_PI = 1.5707963267948966f;
constexpr float INV_TWO_PI = 0.15915494309189535f;
constexpr float LOG_2 = 0.6931471805599453f;
constexpr float INV_LOG_2 = 1.4426950408889634f;
constexpr float LOG10_E = 0.4342944819032518f;

//==============================================================================
// Mathematical Functions
//==============================================================================

// At runtime these use the compiler builtins, which may lower to libm calls. The Xtensa Zephyr
// builds link Zephyr's minimal libc, which has no libm, so the transcendental functions keep the
// portable implementation there. fabsf and sqrtf need no libm.

/**
 * @brief Natural logarithm (base e) for float
 * @param x Input value (must be > 0)
 * @return Natural logarithm of x
 */
constexpr float logf(float x)
{
#if __has_builtin(__builtin_logf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_logf(x);
    }
#endif

    // Handle edge cases
    if (x <= 0.0f) {
        return -1.0e30f;
    }
    if (x == 1.0f) {
        return 0.0f;
    }

    // Constexpr-safe range reduction
    // Normalize x to [1, 2) by repeatedly multiplying/dividing by 2
    float m = x;
    int32_t exponent = 0;

    while (m >= 2.0f) {
        m *= 0.5f;
        exponent++;
    }
    while (m < 1.0f) {
        m *= 2.0f;
        exponent--;
    }

    // Polynomial approximation for log(1+y) where y = m - 1
    float y = m - 1.0f;
    float y2 = y * y;
    float y3 = y2 * y;
    float y4 = y3 * y;
    float y5 = y4 * y;
    float y6 = y5 * y;
    float y7 = y6 * y;
    float y8 = y7 * y;

    float log_m = y - 0.5f * y2 + 0.333333333f * y3 - 0.25f * y4 + 0.2f * y5 - 0.166666667f * y6
        + 0.142857143f * y7 - 0.125f * y8;

    return log_m + static_cast<float>(exponent) * LOG_2;
}

/**
 * @brief Base-10 logarithm for float
 * @param x Input value (must be > 0)
 * @return Base-10 logarithm of x
 */
constexpr float log10f(float x)
{
#if __has_builtin(__builtin_log10f) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_log10f(x);
    }
#endif
    return logf(x) * LOG10_E;
}

/**
 * @brief Exponential function (e^x) for float
 * @param x Exponent value
 * @return e raised to the power x
 */
constexpr float expf(float x)
{
#if __has_builtin(__builtin_expf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_expf(x);
    }
#endif

    if (x < -87.0f) {
        return 0.0f;
    }
    if (x > 88.0f) {
        return 1.0e30f;
    }
    if (x == 0.0f) {
        return 1.0f;
    }

    float n_f = x * INV_LOG_2;
    auto n = static_cast<int32_t>(n_f + (n_f >= 0.0f ? 0.5f : -0.5f));
    float r = x - static_cast<float>(n) * LOG_2;

    // Taylor series for exp(r)
    float r2 = r * r;
    float r3 = r2 * r;
    float r4 = r3 * r;
    float r5 = r4 * r;
    float r6 = r5 * r;

    float exp_r = 1.0f + r + 0.5f * r2 + 0.166666667f * r3 + 0.041666667f * r4 + 0.008333333f * r5
        + 0.001388889f * r6;

    // Multiply by 2^n using constexpr-safe iteration
    if (n == 0) {
        return exp_r;
    }

    float scale = 1.0f;
    int32_t abs_n = n < 0 ? -n : n;
    for (int32_t i = 0; i < abs_n; ++i) {
        scale *= 2.0f;
    }

    return n > 0 ? exp_r * scale : exp_r / scale;
}

// Forward declaration for sqrtf
constexpr float sqrtf(float x);

/**
 * @brief Power function (base^exp) for float
 * @param base Base value
 * @param exp Exponent value
 * @return base raised to the power exp
 */
constexpr float powf(float base, float exp)
{
#if __has_builtin(__builtin_powf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_powf(base, exp);
    }
#endif

    if (exp == 0.0f) {
        return 1.0f;
    }
    if (base == 0.0f) {
        return 0.0f;
    }
    if (base == 1.0f) {
        return 1.0f;
    }
    if (exp == 1.0f) {
        return base;
    }
    if (exp == 2.0f) {
        return base * base;
    }
    if (exp == 0.5f) {
        return sqrtf(base);
    }

    bool negate_result = false;
    float abs_base = base;
    if (base < 0.0f) {
        abs_base = -base;
        auto exp_floor = static_cast<float>(static_cast<int32_t>(exp));
        if (exp == exp_floor) {
            auto int_exp = static_cast<int32_t>(exp);
            if (int_exp % 2 != 0) {
                negate_result = true;
            }
        } else {
            return 0.0f;
        }
    }

    float result = expf(exp * logf(abs_base));
    return negate_result ? -result : result;
}

/**
 * @brief Absolute value for float
 */
constexpr float fabsf(float x)
{
    if (!atl::is_constant_evaluated()) {
        return __builtin_fabsf(x);
    }
    return x >= 0.0f ? x : -x;
}

/**
 * @brief Square root for float (Newton-Raphson)
 */
constexpr float sqrtf(float x)
{
    if (!atl::is_constant_evaluated()) {
        return __builtin_sqrtf(x);
    }

    if (x <= 0.0f) {
        return 0.0f;
    }
    if (x == 1.0f) {
        return 1.0f;
    }

    // Newton-Raphson iteration
    float guess = x * 0.5f;
    for (int i = 0; i < 8; ++i) {
        guess = 0.5f * (guess + x / guess);
    }
    return guess;
}

/**
 * @brief Sine function for float
 * @param x Angle in radians
 */
constexpr float sinf(float x)
{
#if __has_builtin(__builtin_sinf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_sinf(x);
    }
#endif

    // Range reduction to [-PI, PI]
    float n_f = x * INV_TWO_PI;
    auto n = static_cast<int32_t>(n_f + (n_f >= 0.0f ? 0.5f : -0.5f));
    x = x - static_cast<float>(n) * TWO_PI;

    // Further reduce to [-PI/2, PI/2]
    if (x > HALF_PI) {
        x = PI - x;
    } else if (x < -HALF_PI) {
        x = -PI - x;
    }

    // Taylor series: sin(x) = x - x^3/3! + x^5/5! - x^7/7! + x^9/9!
    float x2 = x * x;
    float x3 = x2 * x;
    float x5 = x3 * x2;
    float x7 = x5 * x2;
    float x9 = x7 * x2;

    return x - x3 * 0.166666667f + x5 * 0.008333333f - x7 * 0.000198413f + x9 * 0.000002756f;
}

/**
 * @brief Cosine function for float
 * @param x Angle in radians
 */
constexpr float cosf(float x)
{
#if __has_builtin(__builtin_cosf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_cosf(x);
    }
#endif
    return sinf(x + HALF_PI);
}

/**
 * @brief Tangent function for float
 * @param x Angle in radians
 */
constexpr float tanf(float x)
{
#if __has_builtin(__builtin_tanf) && !defined(__XTENSA__)
    if (!atl::is_constant_evaluated()) {
        return __builtin_tanf(x);
    }
#endif
    float c = cosf(x);
    if (c == 0.0f) {
        return 1.0e30f;
    }
    return sinf(x) / c;
}

} // namespace atl
