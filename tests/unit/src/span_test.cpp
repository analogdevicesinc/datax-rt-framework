/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "atl/span.hpp"

#include "atl/array.hpp"
#include "atl/vector.hpp"
#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Construction Tests
// =============================================================================

TEST_CASE(span_from_c_array)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_from_pointer_and_size)
{
    int arr[5] = {10, 20, 30, 40, 50};
    atl::Span<int> s(arr, 5U);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 10);
    ASSERT_EQ(s[4], 50);
}

TEST_CASE(span_from_pointer_pair)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, arr + 5);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_from_array_container)
{
    atl::Array<int, 5> arr = {{1, 2, 3, 4, 5}};
    atl::Span<int, 5> s(arr);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_from_vector_container)
{
    atl::Vector<int> vec = {1, 2, 3, 4, 5};
    atl::Span<int> s(vec);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_from_const_vector)
{
    const atl::Vector<int> vec = {10, 20, 30};
    atl::Span<const int> s(vec);

    ASSERT_EQ(s.size(), 3U);
    ASSERT_EQ(s[0], 10);
    ASSERT_EQ(s[2], 30);
}

TEST_CASE(span_default_construction)
{
    atl::Span<int> s;

    ASSERT_EQ(s.size(), 0U);
    ASSERT_TRUE(s.empty());
    ASSERT_EQ(s.data(), nullptr);
}

TEST_CASE(span_copy_construction)
{
    int arr[3] = {1, 2, 3};
    atl::Span<int, 3> s1(arr);
    atl::Span<int, 3> s2(s1);

    ASSERT_EQ(s2.size(), 3U);
    ASSERT_EQ(s2.data(), s1.data());
    ASSERT_EQ(s2[0], 1);

    atl::Span<int> d1(arr, 3U);
    atl::Span<int> d2(d1);

    ASSERT_EQ(d2.size(), 3U);
    ASSERT_EQ(d2.data(), d1.data());
}

TEST_CASE(span_fixed_to_dynamic_conversion)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> fixed(arr);
    atl::Span<int> dyn(fixed);

    ASSERT_EQ(dyn.size(), 5U);
    ASSERT_EQ(dyn.data(), fixed.data());
    ASSERT_EQ(dyn[0], 1);
    ASSERT_EQ(dyn[4], 5);
}

TEST_CASE(span_fixed_from_pointer_and_size)
{
    int arr[5] = {10, 20, 30, 40, 50};
    atl::Span<int, 5> s(arr, 5U);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 10);
    ASSERT_EQ(s[4], 50);
}

TEST_CASE(span_fixed_from_pointer_pair)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr, arr + 5);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_dynamic_from_c_array)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr);

    ASSERT_EQ(s.size(), 5U);
    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[4], 5);
}

TEST_CASE(span_mutable_to_const_conversion)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> mut_span(arr);
    atl::Span<const int, 5> const_span(mut_span);

    ASSERT_EQ(const_span.size(), 5U);
    ASSERT_EQ(const_span[0], 1);
    ASSERT_EQ(const_span[4], 5);
}

TEST_CASE(span_dynamic_mutable_to_const_conversion)
{
    int arr[3] = {1, 2, 3};
    atl::Span<int> mut_span(arr, 3U);
    atl::Span<const int> const_span(mut_span);

    ASSERT_EQ(const_span.size(), 3U);
    ASSERT_EQ(const_span[0], 1);
    ASSERT_EQ(const_span[2], 3);
}

TEST_CASE(span_dynamic_to_fixed_conversion)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> dyn(arr, 5U);
    atl::Span<int, 5> fixed(dyn);

    ASSERT_EQ(fixed.size(), 5U);
    ASSERT_EQ(fixed.data(), dyn.data());
    ASSERT_EQ(fixed[0], 1);
}

TEST_CASE(span_ctad_deduction)
{
    int arr[5] = {1, 2, 3, 4, 5};

    atl::Span s1(arr);
    ASSERT_EQ(s1.size(), 5U);
    ASSERT_EQ(s1.extent, 5U);

    atl::Span s2(arr, 5U);
    ASSERT_EQ(s2.size(), 5U);
    ASSERT_EQ(s2.extent, atl::dynamic_extent);
}

// =============================================================================
// Element Access Tests
// =============================================================================

TEST_CASE(span_operator_bracket)
{
    int arr[5] = {10, 20, 30, 40, 50};
    atl::Span<int, 5> s(arr);

    ASSERT_EQ(s[0], 10);
    ASSERT_EQ(s[2], 30);
    ASSERT_EQ(s[4], 50);
}

TEST_CASE(span_at_valid_index)
{
    int arr[3] = {100, 200, 300};
    atl::Span<int, 3> s(arr);

    auto opt = s.at(1);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 200);
}

TEST_CASE(span_at_invalid_index)
{
    int arr[3] = {100, 200, 300};
    atl::Span<int, 3> s(arr);

    auto opt = s.at(3);
    ASSERT_TRUE(opt.is_none());

    atl::Span<int> dyn(arr, 3U);
    auto opt2 = dyn.at(5);
    ASSERT_TRUE(opt2.is_none());
}

TEST_CASE(span_front_back)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    ASSERT_EQ(s.front(), 1);
    ASSERT_EQ(s.back(), 5);

    atl::Span<int> dyn(arr, 5U);
    ASSERT_EQ(dyn.front(), 1);
    ASSERT_EQ(dyn.back(), 5);
}

TEST_CASE(span_mutation_through_span)
{
    int arr[3] = {1, 2, 3};
    atl::Span<int, 3> s(arr);

    s[0] = 10;
    s[2] = 30;

    ASSERT_EQ(arr[0], 10);
    ASSERT_EQ(arr[2], 30);
}

TEST_CASE(span_at_valid_index_dynamic)
{
    int arr[3] = {100, 200, 300};
    atl::Span<int> s(arr, 3U);

    auto opt = s.at(1);
    ASSERT_TRUE(opt.is_some());
    ASSERT_EQ(opt.get_unsafe(), 200);
}

TEST_CASE(span_mutation_through_dynamic_span)
{
    int arr[3] = {1, 2, 3};
    atl::Span<int> s(arr, 3U);

    s[0] = 10;
    s[2] = 30;

    ASSERT_EQ(arr[0], 10);
    ASSERT_EQ(arr[2], 30);
}

TEST_CASE(span_single_element)
{
    int val = 42;
    atl::Span<int, 1> s(&val, 1U);

    ASSERT_EQ(s.front(), s.back());
    ASSERT_EQ(s.front(), 42);
}

// =============================================================================
// Observer Tests
// =============================================================================

TEST_CASE(span_size_bytes)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> fixed(arr);
    ASSERT_EQ(fixed.size_bytes(), 5U * sizeof(int));

    atl::Span<int> dyn(arr, 5U);
    ASSERT_EQ(dyn.size_bytes(), 5U * sizeof(int));
}

TEST_CASE(span_size_bytes_different_types)
{
    char carr[5] = {'a', 'b', 'c', 'd', 'e'};
    int iarr[5] = {1, 2, 3, 4, 5};

    atl::Span<char, 5> cs(carr);
    atl::Span<int, 5> is(iarr);

    ASSERT_EQ(cs.size_bytes(), 5U * sizeof(char));
    ASSERT_EQ(is.size_bytes(), 5U * sizeof(int));
    ASSERT_EQ(cs.size(), is.size());
    ASSERT_TRUE(cs.size_bytes() < is.size_bytes());
}

TEST_CASE(span_empty)
{
    atl::Span<int> empty_span;
    ASSERT_TRUE(empty_span.empty());

    int arr[3] = {1, 2, 3};
    atl::Span<int> non_empty(arr, 3U);
    ASSERT_FALSE(non_empty.empty());
}

// =============================================================================
// Sub-view Tests
// =============================================================================

TEST_CASE(span_first_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.first<3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 1);
    ASSERT_EQ(sub[2], 3);
}

TEST_CASE(span_first_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.first(3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, atl::dynamic_extent);
    ASSERT_EQ(sub[0], 1);
    ASSERT_EQ(sub[2], 3);
}

TEST_CASE(span_last_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.last<3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_last_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.last(3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, atl::dynamic_extent);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_subspan_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.subspan<1, 3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 2);
    ASSERT_EQ(sub[2], 4);
}

TEST_CASE(span_subspan_compile_time_open_end)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.subspan<2>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_subspan_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.subspan(1, 3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub[0], 2);
    ASSERT_EQ(sub[2], 4);
}

TEST_CASE(span_subspan_runtime_open_end)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    auto sub = s.subspan(2);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_dynamic_first_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.first<3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 1);
    ASSERT_EQ(sub[2], 3);
}

TEST_CASE(span_dynamic_last_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.last<3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_dynamic_subspan_compile_time)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.subspan<1, 3>();
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, 3U);
    ASSERT_EQ(sub[0], 2);
    ASSERT_EQ(sub[2], 4);
}

TEST_CASE(span_dynamic_first_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.first(3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, atl::dynamic_extent);
    ASSERT_EQ(sub[0], 1);
    ASSERT_EQ(sub[2], 3);
}

TEST_CASE(span_dynamic_last_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.last(3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub.extent, atl::dynamic_extent);
    ASSERT_EQ(sub[0], 3);
    ASSERT_EQ(sub[2], 5);
}

TEST_CASE(span_dynamic_subspan_runtime)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    auto sub = s.subspan(1, 3);
    ASSERT_EQ(sub.size(), 3U);
    ASSERT_EQ(sub[0], 2);
    ASSERT_EQ(sub[2], 4);
}

// =============================================================================
// Iterator Tests
// =============================================================================

TEST_CASE(span_begin_end)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> s(arr);

    int sum = 0;
    for (int& it : s) {
        sum += it;
    }
    ASSERT_EQ(sum, 15);
}

TEST_CASE(span_range_based_for)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int> s(arr, 5U);

    int sum = 0;
    for (int val : s) {
        sum += val;
    }
    ASSERT_EQ(sum, 15);
}

TEST_CASE(span_const_iterators)
{
    int arr[3] = {10, 20, 30};
    atl::Span<int, 3> s(arr);

    int sum = 0;
    for (int it : s) {
        sum += it;
    }
    ASSERT_EQ(sum, 60);
}

TEST_CASE(span_iterator_distance)
{
    int arr[5] = {1, 2, 3, 4, 5};
    atl::Span<int, 5> fixed(arr);
    ASSERT_EQ(static_cast<size_t>(fixed.end() - fixed.begin()), fixed.size());

    atl::Span<int> dyn(arr, 5U);
    ASSERT_EQ(static_cast<size_t>(dyn.end() - dyn.begin()), dyn.size());
}

TEST_CASE(span_empty_span_iterators)
{
    atl::Span<int> s;

    ASSERT_EQ(s.begin(), s.end());
    ASSERT_EQ(s.cbegin(), s.cend());
}

// =============================================================================
// Const Correctness Tests
// =============================================================================

TEST_CASE(span_const_element_type)
{
    int arr[3] = {1, 2, 3};
    atl::Span<const int, 3> s(arr);

    ASSERT_EQ(s[0], 1);
    ASSERT_EQ(s[1], 2);
    ASSERT_EQ(s[2], 3);
}

TEST_CASE(span_const_from_const_container)
{
    const atl::Array<int, 3> arr = {{10, 20, 30}};
    atl::Span<const int, 3> s(arr);

    ASSERT_EQ(s[0], 10);
    ASSERT_EQ(s[2], 30);
}

TEST_CASE(span_assignment)
{
    int arr1[3] = {1, 2, 3};
    int arr2[3] = {4, 5, 6};
    atl::Span<int, 3> s1(arr1);
    atl::Span<int, 3> s2(arr2);

    s1 = s2;
    ASSERT_EQ(s1.data(), arr2);
    ASSERT_EQ(s1[0], 4);

    atl::Span<int> d1(arr1, 3U);
    atl::Span<int> d2(arr2, 3U);
    d1 = d2;
    ASSERT_EQ(d1.data(), arr2);
}

// =============================================================================
// Type Property Tests
// =============================================================================

TEST_CASE(span_type_aliases)
{
    using S = atl::Span<int, 5>;
    ASSERT_TRUE((atl::is_same_v<S::element_type, int>) );
    ASSERT_TRUE((atl::is_same_v<S::value_type, int>) );
    ASSERT_TRUE((atl::is_same_v<S::size_type, size_t>) );
    ASSERT_TRUE((atl::is_same_v<S::pointer, int*>) );
    ASSERT_TRUE((atl::is_same_v<S::reference, int&>) );
    ASSERT_TRUE((atl::is_same_v<S::iterator, int*>) );

    using CS = atl::Span<const int>;
    ASSERT_TRUE((atl::is_same_v<CS::element_type, const int>) );
    ASSERT_TRUE((atl::is_same_v<CS::value_type, int>) );
}

TEST_CASE(span_extent_constant)
{
    constexpr auto fixed_extent = atl::Span<int, 5>::extent;
    ASSERT_EQ(fixed_extent, 5U);
    ASSERT_EQ(atl::Span<int>::extent, atl::dynamic_extent);
}
