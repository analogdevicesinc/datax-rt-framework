/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "atl/type_traits.hpp"

#ifdef __ZEPHYR__
#    define TESTING_FLUSH() ((void) 0)
#else
#    define TESTING_FLUSH() fflush(stdout)
#endif

namespace testing {

// =============================================================================
// Test Registration
// =============================================================================

struct TestCase
{
    const char* name;
    const char* file;
    void (*fn)();
    TestCase* next;
};

// ODR-safe global registry using inline function with static local
inline TestCase*& get_test_registry()
{
    static TestCase* head = nullptr;
    return head;
}

inline TestCase* register_test(TestCase* tc)
{
    tc->next = get_test_registry();
    get_test_registry() = tc;
    return tc;
}

// =============================================================================
// Test Runner
// =============================================================================

struct TestResult
{
    int total;
    int passed;
    int failed;
};

// Prints registered test names in registration order and returns how many there are.
int list_tests();

// Runs every registered test, or only the test whose name equals a non-null filter.
TestResult run_all_tests(const char* filter = nullptr);

uint64_t monotonic_us();
uint64_t monotonic_ms();

// =============================================================================
// Value Printing for Assertions
// =============================================================================

namespace detail {

    // Primary template with if constexpr for common types
    template<typename T>
    inline void print_value(const T& value)
    {
        using U = atl::remove_cv_t<T>;
        if constexpr (atl::is_same_v<U, bool>) {
            printf("%s", value ? "true" : "false");
        } else if constexpr (atl::is_same_v<U, char>) {
            printf("'%c' (%d)", value, static_cast<int>(value));
        } else if constexpr (atl::is_same_v<U, atl::nullptr_t>) {
            printf("nullptr");
        } else if constexpr (atl::is_floating_point_v<U>) {
            printf("%f", static_cast<double>(value));
        } else if constexpr (atl::is_integral_v<U>) {
            if constexpr (static_cast<U>(-1) < 0) {
                printf("%lld", static_cast<long long>(value));
            } else {
                printf("%llu", static_cast<unsigned long long>(value));
            }
        } else {
            printf("%p", static_cast<const void*>(&value));
        }
    }

    // Pointer types (including C-strings)
    template<typename T>
    inline void print_value(T* const& value)
    {
        if constexpr (atl::is_same_v<atl::remove_cv_t<T>, char>) {
            if (value) {
                printf("\"%s\"", value);
            } else {
                printf("nullptr");
            }
        } else {
            if (value) {
                printf("%p", static_cast<const void*>(value));
            } else {
                printf("nullptr");
            }
        }
    }

} // namespace detail

// =============================================================================
// Assertion Macros
// =============================================================================

#define TESTING_ASSERT_FAIL(file, line, msg) \
    do { /* NOLINT(cppcoreguidelines-avoid-do-while) */ \
        printf("\n%s:%d: Assertion failed: %s\n", file, line, msg); \
        TESTING_FLUSH(); \
        abort(); \
    } while (0)

#define ASSERT_TRUE(cond) \
    do { /* NOLINT(cppcoreguidelines-avoid-do-while) */ \
        if (!(cond)) { \
            printf( \
                "\n%s:%d: Assertion failed: expected true but got false\n", __FILE__, __LINE__ \
            ); \
            printf("  Condition: %s\n", #cond); \
            TESTING_FLUSH(); \
            abort(); \
        } \
    } while (0)

#define ASSERT_FALSE(cond) \
    do { /* NOLINT(cppcoreguidelines-avoid-do-while) */ \
        if (cond) { \
            printf( \
                "\n%s:%d: Assertion failed: expected false but got true\n", __FILE__, __LINE__ \
            ); \
            printf("  Condition: %s\n", #cond); \
            TESTING_FLUSH(); \
            abort(); \
        } \
    } while (0)

// Internal comparison macro generator
#define TESTING_ASSERT_CMP_IMPL(a, b, op, op_str) \
    do { /* NOLINT(cppcoreguidelines-avoid-do-while) */ \
        auto _a_val = (a); /* NOLINT(performance-unnecessary-copy-initialization) */ \
        auto _b_val = (b); /* NOLINT(performance-unnecessary-copy-initialization) */ \
        if (!(_a_val op _b_val)) { \
            printf("\n%s:%d: Assertion failed: %s %s %s\n", __FILE__, __LINE__, #a, op_str, #b); \
            printf("  Left:  "); \
            ::testing::detail::print_value(_a_val); \
            printf("\n  Right: "); \
            ::testing::detail::print_value(_b_val); \
            printf("\n"); \
            TESTING_FLUSH(); \
            abort(); \
        } \
    } while (0)

#define ASSERT_EQ(a, b) TESTING_ASSERT_CMP_IMPL(a, b, ==, "==")
#define ASSERT_NE(a, b) TESTING_ASSERT_CMP_IMPL(a, b, !=, "!=")
#define ASSERT_LT(a, b) TESTING_ASSERT_CMP_IMPL(a, b, <, "<")
#define ASSERT_LE(a, b) TESTING_ASSERT_CMP_IMPL(a, b, <=, "<=")
#define ASSERT_GT(a, b) TESTING_ASSERT_CMP_IMPL(a, b, >, ">")
#define ASSERT_GE(a, b) TESTING_ASSERT_CMP_IMPL(a, b, >=, ">=")
#define ASSERT_NULL(ptr) ASSERT_EQ(ptr, nullptr)
#define ASSERT_NOT_NULL(ptr) ASSERT_NE(ptr, nullptr)

// Helper for absolute value (avoids std::abs dependency)
namespace detail {
    template<typename T>
    inline T abs_diff(T a, T b)
    {
        return (a > b) ? (a - b) : (b - a);
    }
} // namespace detail

#define ASSERT_APPROX_EQ(expected, actual, epsilon) \
    do { /* NOLINT(cppcoreguidelines-avoid-do-while) */ \
        auto _expected = (expected); \
        auto _actual = (actual); \
        auto _epsilon = (epsilon); \
        auto _diff = ::testing::detail::abs_diff(_expected, _actual); \
        if (!(_diff < _epsilon)) { \
            printf( \
                "\n%s:%d: Assertion failed: %s ≈ %s (epsilon: %s)\n", \
                __FILE__, \
                __LINE__, \
                #expected, \
                #actual, \
                #epsilon \
            ); \
            printf("  Expected: "); \
            ::testing::detail::print_value(_expected); \
            printf("\n  Actual:   "); \
            ::testing::detail::print_value(_actual); \
            printf("\n  Diff:     "); \
            ::testing::detail::print_value(_diff); \
            printf("\n  Epsilon:  "); \
            ::testing::detail::print_value(_epsilon); \
            printf("\n"); \
            TESTING_FLUSH(); \
            abort(); \
        } \
    } while (0)

// =============================================================================
// TEST_CASE Macro
// =============================================================================

#define TEST_CASE(test_name) \
    static void test_name(); \
    /* NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) */ \
    static ::testing::TestCase __tc_##test_name = {#test_name, __FILE__, test_name, nullptr}; \
    /* NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables) */ \
    static ::testing::TestCase* __reg_##test_name __attribute__((unused)) = \
        ::testing::register_test(&__tc_##test_name); \
    static void test_name()

} // namespace testing
