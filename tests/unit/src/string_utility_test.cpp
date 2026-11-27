/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/string_utility.hpp"

#include "atl/string.hpp"
#include "framework/test_entry.hpp"

using namespace testing;

// ============================================================================
// StringView Tests
// ============================================================================

TEST_CASE(stringview_construction)
{
    // Default construction
    atl::StringView empty;
    ASSERT_EQ(empty.size(), 0U);
    ASSERT_TRUE(empty.empty());
    ASSERT_EQ(empty.data(), nullptr);

    // From C-string
    atl::StringView from_cstr("hello");
    ASSERT_EQ(from_cstr.size(), 5U);
    ASSERT_FALSE(from_cstr.empty());
    ASSERT_EQ(from_cstr[0], 'h');
    ASSERT_EQ(from_cstr[4], 'o');

    // From pointer + length
    const char* data = "hello world";
    atl::StringView partial(data, 5);
    ASSERT_EQ(partial.size(), 5U);
    ASSERT_EQ(partial[0], 'h');

    // From atl::String
    atl::String str("test");
    atl::StringView from_string(str);
    ASSERT_EQ(from_string.size(), 4U);
    ASSERT_EQ(from_string[0], 't');
}

TEST_CASE(string_utility_stringview_substr)
{
    atl::StringView sv("hello world");

    // Normal substr
    auto sub1 = sv.substr(0, 5);
    ASSERT_TRUE(sub1.is_some());
    ASSERT_EQ(sub1.get_unsafe().size(), 5U);
    ASSERT_EQ(sub1.get_unsafe()[0], 'h');
    ASSERT_EQ(sub1.get_unsafe()[4], 'o');

    // Substr from middle
    auto sub2 = sv.substr(6, 5);
    ASSERT_TRUE(sub2.is_some());
    ASSERT_EQ(sub2.get_unsafe().size(), 5U);
    ASSERT_EQ(sub2.get_unsafe()[0], 'w');

    // Substr to end (no length specified)
    auto sub3 = sv.substr(6);
    ASSERT_TRUE(sub3.is_some());
    ASSERT_EQ(sub3.get_unsafe().size(), 5U);

    // Substr beyond bounds returns atl::None
    auto sub4 = sv.substr(100);
    ASSERT_TRUE(sub4.is_none());

    // Length exceeds available - clips to available
    auto sub5 = sv.substr(6, 100);
    ASSERT_TRUE(sub5.is_some());
    ASSERT_EQ(sub5.get_unsafe().size(), 5U);
}

TEST_CASE(stringview_to_string)
{
    atl::StringView sv("hello");
    atl::String str = sv.to_string();

    ASSERT_EQ(str.size(), 5U);
    ASSERT_EQ(str, atl::String("hello"));
}

TEST_CASE(stringview_equality)
{
    atl::StringView a("hello");
    atl::StringView b("hello");
    atl::StringView c("world");
    atl::StringView d("hell");

    ASSERT_TRUE(a == b);
    ASSERT_FALSE(a == c);
    ASSERT_FALSE(a == d);
    ASSERT_TRUE(a != c);
}

TEST_CASE(string_utility_stringview_parse)
{
    atl::StringView sv_int("42");
    atl::StringView sv_float("3.14");
    atl::StringView sv_neg("-100");

    auto int_result = sv_int.parse<int32_t>();
    ASSERT_TRUE(int_result.is_some());
    ASSERT_EQ(int_result.get_unsafe(), 42);

    auto float_result = sv_float.parse<float>();
    ASSERT_TRUE(float_result.is_some());
    ASSERT_APPROX_EQ(float_result.get_unsafe(), 3.14f, 0.01f);

    ASSERT_EQ(sv_neg.parse<int32_t>().get_or(0), -100);

    // Invalid parse returns default
    atl::StringView sv_bad("abc");
    ASSERT_EQ(sv_bad.parse<int32_t>().get_or(999), 999);
}

// ============================================================================
// SplitIterator Tests
// ============================================================================

TEST_CASE(split_iterator_basic)
{
    atl::String str("a,b,c");

    size_t count = 0;
    const char* expected[] = {"a", "b", "c"};

    for (atl::SplitIterator it(str, ','); it; ++it) {
        ASSERT_LT(count, 3U);
        ASSERT_EQ(*it, atl::StringView(expected[count]));
        ++count;
    }

    ASSERT_EQ(count, 3U);
}

TEST_CASE(split_iterator_single_element)
{
    atl::String str("no_delimiter");

    size_t count = 0;
    for (atl::SplitIterator it(str, ','); it; ++it) {
        ASSERT_EQ((*it).size(), 12U);
        ++count;
    }

    ASSERT_EQ(count, 1U);
}

TEST_CASE(split_iterator_empty_parts)
{
    atl::String str(",a,,b,");

    size_t count = 0;
    for (atl::SplitIterator it(str, ','); it; ++it) {
        ++count;
    }

    // Should produce: "", "a", "", "b", ""
    ASSERT_EQ(count, 5U);
}

TEST_CASE(split_iterator_empty_string)
{
    atl::String str("");

    size_t count = 0;
    for (atl::SplitIterator it(str, ','); it; ++it) {
        ++count;
    }

    // Empty string produces one empty part
    ASSERT_EQ(count, 1U);
}

TEST_CASE(split_iterator_range_based_for)
{
    atl::String str("x,y,z");

    size_t count = 0;
    const char* expected[] = {"x", "y", "z"};

    // Range-based for loop syntax
    for (auto part : atl::SplitIterator(str, ',')) {
        ASSERT_LT(count, 3U);
        ASSERT_EQ(part, atl::StringView(expected[count]));
        ++count;
    }

    ASSERT_EQ(count, 3U);
}

TEST_CASE(split_iterator_range_based_empty_parts)
{
    atl::String str(",a,,b,");

    size_t count = 0;
    for (auto part : atl::SplitIterator(str, ',')) {
        (void) part;
        ++count;
    }

    // Should produce: "", "a", "", "b", ""
    ASSERT_EQ(count, 5U);
}

// ============================================================================
// to_array() Tests (Zero-allocation)
// ============================================================================

TEST_CASE(split_to_basic)
{
    atl::String str("one,two,three");
    atl::StringView parts[4];

    size_t n = atl::SplitIterator::to_array(str, ',', parts, 4);

    ASSERT_EQ(n, 3U);
    ASSERT_EQ(parts[0], atl::StringView("one"));
    ASSERT_EQ(parts[1], atl::StringView("two"));
    ASSERT_EQ(parts[2], atl::StringView("three"));
}

TEST_CASE(split_to_overflow)
{
    atl::String str("a,b,c,d,e");
    atl::StringView parts[3];

    size_t n = atl::SplitIterator::to_array(str, ',', parts, 3);

    // Should return total count even if array too small
    ASSERT_EQ(n, 5U);

    // But array only contains first 3
    ASSERT_EQ(parts[0], atl::StringView("a"));
    ASSERT_EQ(parts[1], atl::StringView("b"));
    ASSERT_EQ(parts[2], atl::StringView("c"));
}

TEST_CASE(split_to_numeric_parsing)
{
    atl::String str("1.5;2.5;3.5");
    atl::StringView parts[3];

    size_t n = atl::SplitIterator::to_array(str, ';', parts, 3);
    ASSERT_EQ(n, 3U);

    float sum = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        sum += parts[i].parse<float>().get_or(0.0f);
    }

    ASSERT_APPROX_EQ(sum, 7.5f, 0.01f);
}

TEST_CASE(split_to_sos_coefficients)
{
    // Simulate SOS coefficient parsing like BiquadNode does
    atl::String sos("0.5,0.0,-0.5,1.0,0.0;0.25,0.5,0.25,0.8,0.1");

    size_t section_count = 0;
    for (atl::SplitIterator sect_it(sos, ';'); sect_it; ++sect_it) {
        atl::StringView vals[6];
        size_t n = atl::SplitIterator::to_array(*sect_it, ',', vals, 6);

        ASSERT_EQ(n, 5U); // 5 coefficients per section
        ++section_count;
    }

    ASSERT_EQ(section_count, 2U);
}

// ============================================================================
// to_view() Tests
// ============================================================================

TEST_CASE(split_view_basic)
{
    atl::String str("alpha,beta,gamma");
    auto views = atl::SplitIterator::to_view(str, ',');

    ASSERT_EQ(views.size(), 3U);
    ASSERT_EQ(views[0], atl::StringView("alpha"));
    ASSERT_EQ(views[1], atl::StringView("beta"));
    ASSERT_EQ(views[2], atl::StringView("gamma"));
}

// ============================================================================
// to_strings() Tests (Allocating)
// ============================================================================

TEST_CASE(split_allocating_basic)
{
    atl::String str("x,y,z");
    auto parts = atl::SplitIterator::to_strings(str, ',');

    ASSERT_EQ(parts.size(), 3U);
    ASSERT_EQ(parts[0], atl::String("x"));
    ASSERT_EQ(parts[1], atl::String("y"));
    ASSERT_EQ(parts[2], atl::String("z"));
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_CASE(split_delimiter_at_boundaries)
{
    // Delimiter at start
    atl::String s1(",a,b");
    atl::StringView p1[4];
    ASSERT_EQ(atl::SplitIterator::to_array(s1, ',', p1, 4), 3U);
    ASSERT_EQ(p1[0].size(), 0U); // empty first part
    ASSERT_EQ(p1[1], atl::StringView("a"));
    ASSERT_EQ(p1[2], atl::StringView("b"));

    // Delimiter at end
    atl::String s2("a,b,");
    atl::StringView p2[4];
    ASSERT_EQ(atl::SplitIterator::to_array(s2, ',', p2, 4), 3U);
    ASSERT_EQ(p2[0], atl::StringView("a"));
    ASSERT_EQ(p2[1], atl::StringView("b"));
    ASSERT_EQ(p2[2].size(), 0U); // empty last part
}

TEST_CASE(split_consecutive_delimiters)
{
    atl::String str("a,,b,,,c");
    atl::StringView parts[10];

    size_t n = atl::SplitIterator::to_array(str, ',', parts, 10);

    // Should get: "a", "", "b", "", "", "c"
    ASSERT_EQ(n, 6U);
    ASSERT_EQ(parts[0], atl::StringView("a"));
    ASSERT_EQ(parts[1].size(), 0U);
    ASSERT_EQ(parts[2], atl::StringView("b"));
    ASSERT_EQ(parts[3].size(), 0U);
    ASSERT_EQ(parts[4].size(), 0U);
    ASSERT_EQ(parts[5], atl::StringView("c"));
}

TEST_CASE(stringview_from_string_lifetime)
{
    // Ensure atl::StringView remains valid while atl::String is alive
    atl::String str("test data");
    atl::StringView sv(str);

    // Modify through view-derived data (should work while str alive)
    ASSERT_EQ(sv.size(), 9U);
    ASSERT_EQ(sv[0], 't');
    ASSERT_EQ(sv[8], 'a');

    // Convert back to atl::String
    atl::String copy = sv.to_string();
    ASSERT_EQ(copy, str);
}
