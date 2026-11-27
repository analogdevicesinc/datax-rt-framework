/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/array.hpp"

#include <stdio.h>

#include "atl/option.hpp"
#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Basic Tests
// =============================================================================

TEST_CASE(array_aggregate_initialization)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};

    ASSERT_EQ(arr.size(), 5U);
    ASSERT_FALSE(arr.empty());
}

TEST_CASE(array_element_access)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};

    for (size_t i = 0; i < arr.size(); ++i) {
        ASSERT_EQ(arr[i], static_cast<int>(i + 1));
        ASSERT_EQ(arr.at(i), atl::Some(static_cast<int>(i + 1)));
    }
}

TEST_CASE(array_data_method)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};

    int* ptr = arr.data();
    ASSERT_EQ(ptr[0], 1);
    ASSERT_EQ(ptr[4], 5);
}

TEST_CASE(array_fill)
{
    atl::Array<int, 10> arr;
    arr.fill(0xdc);
    ASSERT_EQ(arr.at(5), atl::Some(0xdc));
}

TEST_CASE(array_comparison_operators)
{
    atl::Array<int, 3> a = {{1, 2, 3}};
    atl::Array<int, 3> b = {{1, 2, 3}};
    atl::Array<int, 3> c = {{1, 2, 4}};

    ASSERT_EQ(a, b);
    ASSERT_NE(a, c);
}

// =============================================================================
// Iterator Tests
// =============================================================================

TEST_CASE(array_range_based_for)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};

    int sum = 0;
    for (int val : arr) {
        sum += val;
    }
    ASSERT_EQ(sum, 15);
}

TEST_CASE(array_const_iterators)
{
    const atl::Array<int, 3> arr = {{10, 20, 30}};

    int sum = 0;
    for (int it : arr) {
        sum += it;
    }
    ASSERT_EQ(sum, 60);
}

// =============================================================================
// Front/Back Tests
// =============================================================================

TEST_CASE(array_front_back)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};

    ASSERT_EQ(arr.front(), 1);
    ASSERT_EQ(arr.back(), 5);

    arr.front() = 10;
    arr.back() = 50;

    ASSERT_EQ(arr.front(), 10);
    ASSERT_EQ(arr.back(), 50);
}

TEST_CASE(array_const_front_back)
{
    const atl::Array<int, 3> arr = {{100, 200, 300}};

    ASSERT_EQ(arr.front(), 100);
    ASSERT_EQ(arr.back(), 300);
}

TEST_CASE(array_cbegin_cend)
{
    atl::Array<int, 3> arr = {{10, 20, 30}};

    const int* cb = arr.cbegin();
    const int* ce = arr.cend();

    ASSERT_EQ(cb, arr.data());
    ASSERT_EQ(static_cast<size_t>(ce - cb), arr.size());

    int sum = 0;
    for (const int* it = cb; it != ce; ++it) {
        sum += *it;
    }
    ASSERT_EQ(sum, 60);

    const atl::Array<int, 3>& const_arr = arr;
    ASSERT_EQ(const_arr.cbegin(), const_arr.begin());
    ASSERT_EQ(const_arr.cend(), const_arr.end());
}
