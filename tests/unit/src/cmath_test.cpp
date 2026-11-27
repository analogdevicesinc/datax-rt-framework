/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "atl/cmath.hpp"

#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// fabsf Tests
// =============================================================================

TEST_CASE(cmath_fabsf_positive)
{
    float result = atl::fabsf(3.5f);
    ASSERT_APPROX_EQ(result, 3.5f, 0.0001f);
}

TEST_CASE(cmath_fabsf_negative)
{
    float result = atl::fabsf(-3.5f);
    ASSERT_APPROX_EQ(result, 3.5f, 0.0001f);
}

TEST_CASE(cmath_fabsf_zero)
{
    float result = atl::fabsf(0.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_fabsf_constexpr)
{
    constexpr float result = atl::fabsf(-2.5f);
    static_assert(result > 2.4f && result < 2.6f, "fabsf(-2.5) should be ~2.5");
    ASSERT_APPROX_EQ(result, 2.5f, 0.0001f);
}

// =============================================================================
// expf Tests
// =============================================================================

TEST_CASE(cmath_expf_zero)
{
    float result = atl::expf(0.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.0001f);
}

TEST_CASE(cmath_expf_one)
{
    float result = atl::expf(1.0f);
    ASSERT_APPROX_EQ(result, 2.71828f, 0.001f);
}

TEST_CASE(cmath_expf_negative)
{
    float result = atl::expf(-1.0f);
    ASSERT_APPROX_EQ(result, 0.36788f, 0.001f);
}

TEST_CASE(cmath_expf_constexpr)
{
    constexpr float result = atl::expf(0.0f);
    static_assert(result > 0.99f && result < 1.01f, "expf(0) should be 1");
    ASSERT_APPROX_EQ(result, 1.0f, 0.0001f);
}

// =============================================================================
// logf Tests
// =============================================================================

TEST_CASE(cmath_logf_one)
{
    float result = atl::logf(1.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_logf_e)
{
    float result = atl::logf(2.71828f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

TEST_CASE(cmath_logf_ten)
{
    float result = atl::logf(10.0f);
    ASSERT_APPROX_EQ(result, 2.302585f, 0.001f);
}

TEST_CASE(cmath_logf_constexpr)
{
    constexpr float result = atl::logf(1.0f);
    static_assert(result > -0.01f && result < 0.01f, "logf(1) should be 0");
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

// =============================================================================
// log10f Tests
// =============================================================================

TEST_CASE(cmath_log10f_one)
{
    float result = atl::log10f(1.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_log10f_ten)
{
    float result = atl::log10f(10.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

TEST_CASE(cmath_log10f_hundred)
{
    float result = atl::log10f(100.0f);
    ASSERT_APPROX_EQ(result, 2.0f, 0.001f);
}

TEST_CASE(cmath_log10f_constexpr)
{
    constexpr float result = atl::log10f(10.0f);
    static_assert(result > 0.99f && result < 1.01f, "log10f(10) should be 1");
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

// =============================================================================
// sinf Tests
// =============================================================================

TEST_CASE(cmath_sinf_zero)
{
    float result = atl::sinf(0.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_sinf_pi_half)
{
    float result = atl::sinf(atl::HALF_PI);
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

TEST_CASE(cmath_sinf_pi)
{
    float result = atl::sinf(atl::PI);
    ASSERT_APPROX_EQ(result, 0.0f, 0.001f);
}

TEST_CASE(cmath_sinf_negative)
{
    float result = atl::sinf(-atl::HALF_PI);
    ASSERT_APPROX_EQ(result, -1.0f, 0.001f);
}

TEST_CASE(cmath_sinf_constexpr)
{
    constexpr float result = atl::sinf(0.0f);
    static_assert(result > -0.01f && result < 0.01f, "sinf(0) should be 0");
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

// =============================================================================
// cosf Tests
// =============================================================================

TEST_CASE(cmath_cosf_zero)
{
    float result = atl::cosf(0.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

TEST_CASE(cmath_cosf_pi_half)
{
    float result = atl::cosf(atl::HALF_PI);
    ASSERT_APPROX_EQ(result, 0.0f, 0.001f);
}

TEST_CASE(cmath_cosf_pi)
{
    float result = atl::cosf(atl::PI);
    ASSERT_APPROX_EQ(result, -1.0f, 0.001f);
}

TEST_CASE(cmath_cosf_constexpr)
{
    constexpr float result = atl::cosf(0.0f);
    static_assert(result > 0.99f && result < 1.01f, "cosf(0) should be 1");
    ASSERT_APPROX_EQ(result, 1.0f, 0.001f);
}

// =============================================================================
// tanf Tests
// =============================================================================

TEST_CASE(cmath_tanf_zero)
{
    float result = atl::tanf(0.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_tanf_pi_quarter)
{
    float result = atl::tanf(atl::PI / 4.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.01f);
}

TEST_CASE(cmath_tanf_constexpr)
{
    constexpr float result = atl::tanf(0.0f);
    static_assert(result > -0.01f && result < 0.01f, "tanf(0) should be 0");
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

// =============================================================================
// sqrtf Tests
// =============================================================================

TEST_CASE(cmath_sqrtf_zero)
{
    float result = atl::sqrtf(0.0f);
    ASSERT_APPROX_EQ(result, 0.0f, 0.0001f);
}

TEST_CASE(cmath_sqrtf_one)
{
    float result = atl::sqrtf(1.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.0001f);
}

TEST_CASE(cmath_sqrtf_four)
{
    float result = atl::sqrtf(4.0f);
    ASSERT_APPROX_EQ(result, 2.0f, 0.0001f);
}

TEST_CASE(cmath_sqrtf_two)
{
    float result = atl::sqrtf(2.0f);
    ASSERT_APPROX_EQ(result, 1.41421f, 0.001f);
}

TEST_CASE(cmath_sqrtf_constexpr)
{
    constexpr float result = atl::sqrtf(4.0f);
    static_assert(result > 1.99f && result < 2.01f, "sqrtf(4) should be 2");
    ASSERT_APPROX_EQ(result, 2.0f, 0.0001f);
}

// =============================================================================
// powf Tests
// =============================================================================

TEST_CASE(cmath_powf_zero_exp)
{
    float result = atl::powf(5.0f, 0.0f);
    ASSERT_APPROX_EQ(result, 1.0f, 0.0001f);
}

TEST_CASE(cmath_powf_one_exp)
{
    float result = atl::powf(5.0f, 1.0f);
    ASSERT_APPROX_EQ(result, 5.0f, 0.0001f);
}

TEST_CASE(cmath_powf_two_exp)
{
    float result = atl::powf(3.0f, 2.0f);
    ASSERT_APPROX_EQ(result, 9.0f, 0.001f);
}

TEST_CASE(cmath_powf_half_exp)
{
    float result = atl::powf(4.0f, 0.5f);
    ASSERT_APPROX_EQ(result, 2.0f, 0.001f);
}

TEST_CASE(cmath_powf_fractional)
{
    float result = atl::powf(2.0f, 3.5f);
    ASSERT_APPROX_EQ(result, 11.3137f, 0.01f);
}

TEST_CASE(cmath_powf_constexpr)
{
    constexpr float result = atl::powf(2.0f, 3.0f);
    static_assert(result > 7.99f && result < 8.01f, "powf(2,3) should be 8");
    ASSERT_APPROX_EQ(result, 8.0f, 0.001f);
}
