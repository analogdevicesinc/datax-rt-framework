/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/string.hpp"

#include <limits.h>
#include <stdio.h>

#include "framework/test_entry.hpp"

using namespace testing;

// ============================================================================
// Test helpers
// ============================================================================

namespace {

template<typename T>
void assert_parses_to(const char* str, T expected)
{
    auto result = atl::String(str).parse<T>();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), expected);
}

template<typename T>
void assert_parse_fails(const char* str)
{
    ASSERT_TRUE(atl::String(str).parse<T>().is_none());
}

template<typename T>
void assert_roundtrip(T value)
{
    auto result = atl::String::from(value).template parse<T>();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), value);
}

} // anonymous namespace

// ============================================================================
// Basic atl::String Tests
// ============================================================================

TEST_CASE(string_basic_operations)
{
    atl::String str1("Hello");
    atl::String str2(" World");
    atl::String str3 = str1 + str2;

    ASSERT_EQ(str1.size(), 5U);
    ASSERT_EQ(str2.size(), 6U);
    ASSERT_EQ(str3.size(), 11U);
    ASSERT_NE(str3, str1);
    ASSERT_NE(str3, str2);

    auto* pStr = new atl::String(str3);
    ASSERT_EQ(pStr->size(), 11U);
    ASSERT_EQ(str3, *pStr);
    delete pStr;
}

// ============================================================================
// Float Parsing Tests
// ============================================================================

TEST_CASE(string_parse_float)
{
    ASSERT_APPROX_EQ(3.14f, atl::String("3.14").parse<float>().get_unsafe(), 1e-5f);
    ASSERT_APPROX_EQ(-2.5f, atl::String("-2.5").parse<float>().get_unsafe(), 1e-5f);
    ASSERT_APPROX_EQ(0.0f, atl::String("0.0").parse<float>().get_unsafe(), 1e-5f);
    ASSERT_APPROX_EQ(42.0f, atl::String("42").parse<float>().get_unsafe(), 1e-5f);
    ASSERT_APPROX_EQ(1.5f, atl::String("+1.5").parse<float>().get_unsafe(), 1e-5f);
    ASSERT_APPROX_EQ(1e10f, atl::String("1e10").parse<float>().get_unsafe(), 1e5f);
    ASSERT_APPROX_EQ(2.5e-3f, atl::String("2.5e-3").parse<float>().get_unsafe(), 1e-8f);
    ASSERT_APPROX_EQ(3.14f, atl::String("  3.14  ").parse<float>().get_unsafe(), 1e-5f);

    assert_parse_fails<float>("");
    assert_parse_fails<float>("   ");
    assert_parse_fails<float>("abc");
    assert_parse_fails<float>("3.14abc");
}

TEST_CASE(string_parse_double)
{
    ASSERT_APPROX_EQ(
        3.14159265358979, atl::String("3.14159265358979").parse<double>().get_unsafe(), 1e-10
    );
    ASSERT_APPROX_EQ(-2.5, atl::String("-2.5").parse<double>().get_unsafe(), 1e-10);
    ASSERT_APPROX_EQ(1e100, atl::String("1e100").parse<double>().get_unsafe(), 1e90);

    assert_parse_fails<double>("");
    assert_parse_fails<double>("not_a_number");
}

// ============================================================================
// Signed Integer Parsing Tests
// ============================================================================

TEST_CASE(string_parse_int8)
{
    assert_parses_to<int8_t>("0", 0);
    assert_parses_to<int8_t>("127", INT8_MAX);
    assert_parses_to<int8_t>("-128", INT8_MIN);
    assert_parses_to<int8_t>("  42  ", 42);
    assert_parse_fails<int8_t>("128");
    assert_parse_fails<int8_t>("-129");
}

TEST_CASE(string_parse_int16)
{
    assert_parses_to<int16_t>("0", 0);
    assert_parses_to<int16_t>("32767", INT16_MAX);
    assert_parses_to<int16_t>("-32768", INT16_MIN);
    assert_parse_fails<int16_t>("32768");
    assert_parse_fails<int16_t>("-32769");
}

TEST_CASE(string_parse_int32)
{
    assert_parses_to<int32_t>("0", 0);
    assert_parses_to<int32_t>("2147483647", INT32_MAX);
    assert_parses_to<int32_t>("-2147483648", INT32_MIN);
    assert_parse_fails<int32_t>("");
    assert_parse_fails<int32_t>("abc");
}

TEST_CASE(string_parse_int64)
{
    assert_parses_to<int64_t>("0", 0);
    assert_parses_to<int64_t>("9223372036854775807", INT64_MAX);
    assert_parses_to<int64_t>("-9223372036854775808", INT64_MIN);
}

// ============================================================================
// Unsigned Integer Parsing Tests
// ============================================================================

TEST_CASE(string_parse_uint8)
{
    assert_parses_to<uint8_t>("0", 0);
    assert_parses_to<uint8_t>("255", UINT8_MAX);
    assert_parses_to<uint8_t>("  100  ", 100);
    assert_parse_fails<uint8_t>("256");
    assert_parse_fails<uint8_t>("-1");
}

TEST_CASE(string_parse_uint16)
{
    assert_parses_to<uint16_t>("0", 0);
    assert_parses_to<uint16_t>("65535", UINT16_MAX);
    assert_parse_fails<uint16_t>("65536");
    assert_parse_fails<uint16_t>("-1");
}

TEST_CASE(string_parse_uint32)
{
    assert_parses_to<uint32_t>("0", 0);
    assert_parses_to<uint32_t>("4294967295", UINT32_MAX);
    assert_parse_fails<uint32_t>("-1");
    assert_parse_fails<uint32_t>("");
    assert_parse_fails<uint32_t>("abc");
}

TEST_CASE(string_parse_uint64)
{
    assert_parses_to<uint64_t>("0", 0);
    assert_parses_to<uint64_t>("18446744073709551615", UINT64_MAX);
    assert_parse_fails<uint64_t>("-1");
}

// ============================================================================
// Roundtrip Tests
// ============================================================================

TEST_CASE(string_roundtrip_signed_integers)
{
    assert_roundtrip<int8_t>(0);
    assert_roundtrip<int8_t>(INT8_MAX);
    assert_roundtrip<int8_t>(INT8_MIN);
    assert_roundtrip<int16_t>(INT16_MAX);
    assert_roundtrip<int16_t>(INT16_MIN);
    assert_roundtrip<int32_t>(INT32_MAX);
    assert_roundtrip<int32_t>(INT32_MIN);
    assert_roundtrip<int64_t>(INT64_MAX);
    assert_roundtrip<int64_t>(INT64_MIN);
}

TEST_CASE(string_roundtrip_unsigned_integers)
{
    assert_roundtrip<uint8_t>(0);
    assert_roundtrip<uint8_t>(UINT8_MAX);
    assert_roundtrip<uint16_t>(UINT16_MAX);
    assert_roundtrip<uint32_t>(UINT32_MAX);
    assert_roundtrip<uint64_t>(UINT64_MAX);
}

TEST_CASE(string_roundtrip_range)
{
    for (int i = -100; i <= 100; ++i) {
        assert_roundtrip<int32_t>(i);
    }
}

TEST_CASE(string_roundtrip_floats)
{
    float test_floats[] = {0.0f, 1.0f, -1.0f, 3.14f, -2.718f, 1000.5f};
    for (float f : test_floats) {
        auto parsed = atl::String::from(f).parse<float>();
        ASSERT_TRUE(parsed.is_some());
        ASSERT_APPROX_EQ(f, parsed.get_unsafe(), 0.001f);
    }
}

TEST_CASE(string_roundtrip_doubles)
{
    double test_doubles[] = {0.0, 1.0, -1.0, 3.14159};
    for (double d : test_doubles) {
        auto parsed = atl::String::from(d).parse<double>();
        ASSERT_TRUE(parsed.is_some());
        ASSERT_APPROX_EQ(d, parsed.get_unsafe(), 1e-5);
    }
}

// ============================================================================
// Constructor Edge Cases
// ============================================================================

TEST_CASE(string_nullptr_constructor)
{
    atl::String str(nullptr);
    ASSERT_TRUE(str.empty());
    ASSERT_EQ(str.size(), 0U);
    ASSERT_EQ(strcmp(str.c_str(), ""), 0);

    // Can still use normally after nullptr construction
    str = atl::String("recovered");
    ASSERT_EQ(strcmp(str.c_str(), "recovered"), 0);
}

TEST_CASE(string_empty_cstring_constructor)
{
    atl::String str("");
    ASSERT_TRUE(str.empty());
    ASSERT_EQ(str.size(), 0U);
}

TEST_CASE(string_single_char_constructor)
{
    atl::String str("x");
    ASSERT_EQ(str.size(), 1U);
    ASSERT_EQ(str[0], 'x');
}

// ============================================================================
// Clear Tests
// ============================================================================

TEST_CASE(string_clear)
{
    atl::String str("Hello World");
    ASSERT_FALSE(str.empty());

    str.clear();
    ASSERT_TRUE(str.empty());
    ASSERT_EQ(str.size(), 0U);
    ASSERT_EQ(strcmp(str.c_str(), ""), 0);

    // Can reuse after clear
    str = atl::String("reused");
    ASSERT_EQ(strcmp(str.c_str(), "reused"), 0);
}

TEST_CASE(string_clear_empty)
{
    atl::String str;
    str.clear();
    ASSERT_TRUE(str.empty());

    // Double clear
    str.clear();
    ASSERT_TRUE(str.empty());
}

// ============================================================================
// Substr Tests (delegates to atl::StringView - detailed tests in stringview_substr)
// ============================================================================

TEST_CASE(string_substr_delegation)
{
    atl::String str("Hello World");

    // Verify atl::String::substr delegates correctly to atl::StringView
    ASSERT_EQ(str.substr(0, 5).get_unsafe(), atl::StringView("Hello"));
    ASSERT_EQ(str.substr(6).get_unsafe(), atl::StringView("World"));

    // The len parameter must be passed through (regression test for bug fix)
    ASSERT_EQ(str.substr(0, 3).get_unsafe(), atl::StringView("Hel"));

    // Edge cases
    ASSERT_TRUE(str.substr(100).is_none());
    ASSERT_TRUE(str.substr(11).get_unsafe().empty());
}

// ============================================================================
// Find Tests (delegates to atl::StringView - detailed tests in stringview_find)
// ============================================================================

TEST_CASE(string_find_delegation)
{
    atl::String str("hello hello world");

    // Verify atl::String::find delegates correctly to atl::StringView
    ASSERT_EQ(str.find('h').get_unsafe(), 0U);
    ASSERT_EQ(str.find('h', 1).get_unsafe(), 6U);
    ASSERT_TRUE(str.find('z').is_none());

    ASSERT_EQ(str.find(atl::StringView("hello")).get_unsafe(), 0U);
    ASSERT_EQ(str.find(atl::StringView("hello"), 1).get_unsafe(), 6U);
    ASSERT_TRUE(str.find(atl::StringView("xyz")).is_none());

    // Empty needle returns start position
    ASSERT_EQ(str.find(atl::StringView("")).get_unsafe(), 0U);

    // rfind delegation
    ASSERT_EQ(str.rfind('h').get_unsafe(), 6U);
    ASSERT_EQ(str.rfind(atl::StringView("hello")).get_unsafe(), 6U);
}

// ============================================================================
// Append Tests
// ============================================================================

TEST_CASE(string_append)
{
    atl::String str("Hello");
    str.append(atl::String(" World"));
    ASSERT_EQ(strcmp(str.c_str(), "Hello World"), 0);

    // Chaining
    str.append(atl::String("!")).append(atl::String("!"));
    ASSERT_EQ(strcmp(str.c_str(), "Hello World!!"), 0);
}

TEST_CASE(string_append_edge_cases)
{
    // Append empty to non-empty
    atl::String str1("Hello");
    str1.append(atl::String());
    ASSERT_EQ(strcmp(str1.c_str(), "Hello"), 0);

    // Append to empty
    atl::String str2;
    str2.append(atl::String("Hello"));
    ASSERT_EQ(strcmp(str2.c_str(), "Hello"), 0);

    // Append empty to empty
    atl::String str3;
    str3.append(atl::String());
    ASSERT_TRUE(str3.empty());
}

TEST_CASE(string_operator_plus_equals)
{
    atl::String str;
    str += atl::String("a");
    str += atl::String("b");
    str += atl::String("c");
    ASSERT_EQ(strcmp(str.c_str(), "abc"), 0);
}

// ============================================================================
// Trim Tests (delegates to atl::StringView - detailed tests in stringview_trim)
// ============================================================================

TEST_CASE(string_trim_delegation)
{
    // Verify atl::String::trim/ltrim/rtrim delegate correctly to atl::StringView
    atl::String s("  hello  ");
    ASSERT_EQ(s.trim(), atl::StringView("hello"));
    ASSERT_EQ(s.ltrim(), atl::StringView("hello  "));
    ASSERT_EQ(s.rtrim(), atl::StringView("  hello"));

    // Edge case: empty string
    atl::String empty;
    ASSERT_TRUE(empty.trim().empty());
}

// ============================================================================
// Iterator Tests
// ============================================================================

TEST_CASE(string_iterators)
{
    atl::String str("abc");

    // Range-based for (read)
    char buf[4] = {0};
    size_t i = 0;
    for (char c : str) {
        buf[i++] = c;
    }
    ASSERT_EQ(strcmp(buf, "abc"), 0);

    // Range-based for (modify) - atl::String iterators are mutable
    for (char& c : str) {
        c = static_cast<char>(c - 'a' + 'A');
    }
    ASSERT_EQ(strcmp(str.c_str(), "ABC"), 0);

    // Pointer arithmetic
    ASSERT_EQ(static_cast<size_t>(str.end() - str.begin()), str.size());
    ASSERT_EQ(str.cbegin(), str.begin());

    // Empty string
    atl::String empty;
    ASSERT_EQ(empty.begin(), empty.end());
}

// ============================================================================
// npos Constant
// ============================================================================

TEST_CASE(string_npos)
{
    ASSERT_EQ(atl::String::npos, static_cast<size_t>(-1));
    ASSERT_TRUE(atl::String::npos > 0); // Max value
}

// ============================================================================
// StringView Tests
// ============================================================================

TEST_CASE(stringview_constructors)
{
    // Default constructor
    atl::StringView sv1;
    ASSERT_TRUE(sv1.empty());
    ASSERT_EQ(sv1.size(), 0U);

    // From null-terminated string
    atl::StringView sv2("hello");
    ASSERT_EQ(sv2.size(), 5U);
    ASSERT_EQ(sv2, atl::StringView("hello"));

    // From pointer + length
    const char* data = "hello world";
    atl::StringView sv3(data, 5);
    ASSERT_EQ(sv3.size(), 5U);
    ASSERT_EQ(sv3, atl::StringView("hello"));

    // From nullptr
    atl::StringView sv4(nullptr);
    ASSERT_TRUE(sv4.empty());
    ASSERT_EQ(sv4.data(), nullptr);

    // From atl::String
    atl::String str("test");
    atl::StringView sv5(str);
    ASSERT_EQ(sv5.size(), 4U);
    ASSERT_EQ(sv5, atl::StringView("test"));
}

TEST_CASE(stringview_at_front_back)
{
    atl::StringView sv("hello");

    // at() with valid indices
    ASSERT_TRUE(sv.at(0).is_some());
    ASSERT_EQ(sv.at(0).get_unsafe(), 'h');
    ASSERT_EQ(sv.at(4).get_unsafe(), 'o');

    // at() with invalid index
    ASSERT_TRUE(sv.at(5).is_none());
    ASSERT_TRUE(sv.at(100).is_none());

    // front() and back()
    ASSERT_TRUE(sv.front().is_some());
    ASSERT_EQ(sv.front().get_unsafe(), 'h');
    ASSERT_TRUE(sv.back().is_some());
    ASSERT_EQ(sv.back().get_unsafe(), 'o');

    // front() and back() on empty
    atl::StringView empty;
    ASSERT_TRUE(empty.front().is_none());
    ASSERT_TRUE(empty.back().is_none());
}

TEST_CASE(stringview_substr)
{
    atl::StringView sv("Hello World");

    // Basic extraction
    ASSERT_TRUE(sv.substr(0, 5).is_some());
    ASSERT_EQ(sv.substr(0, 5).get_unsafe(), atl::StringView("Hello"));
    ASSERT_EQ(sv.substr(6, 5).get_unsafe(), atl::StringView("World"));
    ASSERT_EQ(sv.substr(6).get_unsafe(), atl::StringView("World"));

    // With npos (to end)
    ASSERT_EQ(sv.substr(2, atl::StringView::npos).get_unsafe(), atl::StringView("llo World"));

    // Zero length
    ASSERT_TRUE(sv.substr(3, 0).is_some());
    ASSERT_TRUE(sv.substr(3, 0).get_unsafe().empty());

    // Position at exact end
    ASSERT_TRUE(sv.substr(11).is_some());
    ASSERT_TRUE(sv.substr(11).get_unsafe().empty());

    // Position beyond end
    ASSERT_TRUE(sv.substr(100).is_none());
}

TEST_CASE(stringview_find)
{
    atl::StringView sv("hello hello world");

    // Find char
    ASSERT_EQ(sv.find('h').get_unsafe(), 0U);
    ASSERT_EQ(sv.find('h', 1).get_unsafe(), 6U);
    ASSERT_TRUE(sv.find('z').is_none());

    // Find atl::StringView
    ASSERT_EQ(sv.find(atl::StringView("hello")).get_unsafe(), 0U);
    ASSERT_EQ(sv.find(atl::StringView("hello"), 1).get_unsafe(), 6U);
    ASSERT_EQ(sv.find(atl::StringView("world")).get_unsafe(), 12U);
    ASSERT_TRUE(sv.find(atl::StringView("xyz")).is_none());

    // Empty needle returns start position
    ASSERT_EQ(sv.find(atl::StringView("")).get_unsafe(), 0U);
    ASSERT_EQ(sv.find(atl::StringView(""), 5).get_unsafe(), 5U);
}

TEST_CASE(stringview_rfind)
{
    atl::StringView sv("hello hello world");

    // rfind char
    ASSERT_EQ(sv.rfind('h').get_unsafe(), 6U);
    ASSERT_EQ(sv.rfind('h', 5).get_unsafe(), 0U);
    ASSERT_TRUE(sv.rfind('z').is_none());

    // rfind atl::StringView
    ASSERT_EQ(sv.rfind(atl::StringView("hello")).get_unsafe(), 6U);
    ASSERT_EQ(sv.rfind(atl::StringView("hello"), 5).get_unsafe(), 0U);
    ASSERT_EQ(sv.rfind(atl::StringView("world")).get_unsafe(), 12U);
    ASSERT_TRUE(sv.rfind(atl::StringView("xyz")).is_none());

    // Empty string rfind
    atl::StringView empty;
    ASSERT_TRUE(empty.rfind('a').is_none());
}

TEST_CASE(stringview_starts_ends_with)
{
    atl::StringView sv("hello world");

    // starts_with atl::StringView
    ASSERT_TRUE(sv.starts_with(atl::StringView("hello")));
    ASSERT_TRUE(sv.starts_with(atl::StringView("hello world")));
    ASSERT_TRUE(sv.starts_with(atl::StringView("")));
    ASSERT_FALSE(sv.starts_with(atl::StringView("world")));
    ASSERT_FALSE(sv.starts_with(atl::StringView("hello world!")));

    // starts_with char
    ASSERT_TRUE(sv.starts_with('h'));
    ASSERT_FALSE(sv.starts_with('w'));

    // ends_with atl::StringView
    ASSERT_TRUE(sv.ends_with(atl::StringView("world")));
    ASSERT_TRUE(sv.ends_with(atl::StringView("hello world")));
    ASSERT_TRUE(sv.ends_with(atl::StringView("")));
    ASSERT_FALSE(sv.ends_with(atl::StringView("hello")));

    // ends_with char
    ASSERT_TRUE(sv.ends_with('d'));
    ASSERT_FALSE(sv.ends_with('o'));

    // Empty atl::StringView
    atl::StringView empty;
    ASSERT_TRUE(empty.starts_with(atl::StringView("")));
    ASSERT_FALSE(empty.starts_with('a'));
}

TEST_CASE(stringview_contains)
{
    atl::StringView sv("hello world");

    // contains char
    ASSERT_TRUE(sv.contains('h'));
    ASSERT_TRUE(sv.contains(' '));
    ASSERT_FALSE(sv.contains('z'));

    // contains atl::StringView
    ASSERT_TRUE(sv.contains(atl::StringView("hello")));
    ASSERT_TRUE(sv.contains(atl::StringView("world")));
    ASSERT_TRUE(sv.contains(atl::StringView("lo wo")));
    ASSERT_FALSE(sv.contains(atl::StringView("xyz")));
}

TEST_CASE(stringview_trim)
{
    // trim
    ASSERT_EQ(atl::StringView("  hello  ").trim(), atl::StringView("hello"));
    ASSERT_EQ(atl::StringView(" \t\n\rhello\r\n\t ").trim(), atl::StringView("hello"));
    ASSERT_EQ(atl::StringView("hello").trim(), atl::StringView("hello"));
    ASSERT_TRUE(atl::StringView("   ").trim().empty());
    ASSERT_TRUE(atl::StringView().trim().empty());

    // ltrim
    ASSERT_EQ(atl::StringView("  hello  ").ltrim(), atl::StringView("hello  "));
    ASSERT_TRUE(atl::StringView("   ").ltrim().empty());

    // rtrim
    ASSERT_EQ(atl::StringView("  hello  ").rtrim(), atl::StringView("  hello"));
    ASSERT_TRUE(atl::StringView("   ").rtrim().empty());
}

TEST_CASE(stringview_comparison_operators)
{
    atl::StringView a("abc");
    atl::StringView b("abd");
    atl::StringView c("abc");
    atl::StringView d("ab");

    // Equality
    ASSERT_TRUE(a == c);
    ASSERT_FALSE(a == b);

    // Less than
    ASSERT_TRUE(a < b); // 'c' < 'd'
    ASSERT_FALSE(b < a);
    ASSERT_TRUE(d < a); // "ab" < "abc" (prefix)
    ASSERT_FALSE(a < d);

    // Less than or equal
    ASSERT_TRUE(a <= c); // equal
    ASSERT_TRUE(a <= b); // less
    ASSERT_FALSE(b <= a);

    // Greater than
    ASSERT_TRUE(b > a);
    ASSERT_FALSE(a > b);
    ASSERT_TRUE(a > d);

    // Greater than or equal
    ASSERT_TRUE(a >= c); // equal
    ASSERT_TRUE(b >= a); // greater
    ASSERT_FALSE(a >= b);
}

TEST_CASE(stringview_iterators)
{
    atl::StringView sv("abc");

    // Range-based for
    char buf[4] = {0};
    size_t i = 0;
    for (char c : sv) {
        buf[i++] = c;
    }
    ASSERT_EQ(atl::StringView(buf), atl::StringView("abc"));

    // begin/end/cbegin/cend
    ASSERT_EQ(sv.begin(), sv.cbegin());
    ASSERT_EQ(sv.end(), sv.cend());
    ASSERT_EQ(static_cast<size_t>(sv.end() - sv.begin()), sv.size());

    // Empty atl::StringView
    atl::StringView empty;
    ASSERT_EQ(empty.begin(), empty.end());
}

TEST_CASE(stringview_npos)
{
    ASSERT_EQ(atl::StringView::npos, static_cast<size_t>(-1));
}

TEST_CASE(stringview_parse)
{
    // Parse integers directly from atl::StringView (no heap allocation)
    ASSERT_EQ(atl::StringView("42").parse<int32_t>().get_unsafe(), 42);
    ASSERT_EQ(atl::StringView("-123").parse<int32_t>().get_unsafe(), -123);
    ASSERT_EQ(atl::StringView("255").parse<uint8_t>().get_unsafe(), 255U);

    // Whitespace is trimmed during parsing
    ASSERT_EQ(atl::StringView("  42  ").parse<int32_t>().get_unsafe(), 42);

    // Parse from non-null-terminated substring
    const char* data = "value=123,next";
    atl::StringView sv(data + 6, 3); // "123"
    ASSERT_EQ(sv.parse<int32_t>().get_unsafe(), 123);

    // Parse floats
    ASSERT_TRUE(atl::StringView("3.14").parse<float>().is_some());
    ASSERT_APPROX_EQ(atl::StringView("3.14").parse<float>().get_unsafe(), 3.14f, 0.01f);

    // Invalid input
    ASSERT_TRUE(atl::StringView("abc").parse<int32_t>().is_none());
    ASSERT_TRUE(atl::StringView("").parse<int32_t>().is_none());
    ASSERT_TRUE(atl::StringView().parse<int32_t>().is_none());
}

// ============================================================================
// Additional atl::String Tests
// ============================================================================

TEST_CASE(string_char_repeat_constructor)
{
    atl::String str('x', 5);
    ASSERT_EQ(str.size(), 5U);
    ASSERT_EQ(str, atl::String("xxxxx"));

    // Zero count
    atl::String empty('a', 0);
    ASSERT_TRUE(empty.empty());
}

TEST_CASE(string_move_semantics)
{
    // Move constructor
    atl::String original("hello");
    atl::String moved(atl::move(original));
    ASSERT_EQ(moved, atl::String("hello"));
    ASSERT_TRUE(original.empty());

    // Move assignment
    atl::String target("old");
    atl::String source("new");
    target = atl::move(source);
    ASSERT_EQ(target, atl::String("new"));
    ASSERT_TRUE(source.empty());
}

TEST_CASE(string_reserve_capacity)
{
    atl::String str;
    ASSERT_EQ(str.capacity(), 0U);

    // Reserve increases capacity
    str.reserve(100);
    ASSERT_TRUE(str.capacity() >= 101); // +1 for null terminator
    ASSERT_TRUE(str.empty()); // Size unchanged

    // Reserve smaller does nothing
    size_t old_cap = str.capacity();
    str.reserve(10);
    ASSERT_EQ(str.capacity(), old_cap);

    // Append uses capacity
    str = atl::String("hello");
    str.reserve(50);
    size_t cap_after_reserve = str.capacity();
    str.append(atl::String(" world"));
    ASSERT_EQ(str.capacity(), cap_after_reserve); // No reallocation
}

TEST_CASE(string_shrink_to_fit)
{
    atl::String str("hello");
    str.reserve(100);
    ASSERT_TRUE(str.capacity() >= 101);

    str.shrink_to_fit();
    ASSERT_EQ(str.capacity(), 6U); // 5 chars + null terminator
    ASSERT_EQ(str, atl::String("hello"));

    // Shrink empty string
    atl::String empty;
    empty.reserve(100);
    empty.shrink_to_fit();
    ASSERT_EQ(empty.capacity(), 0U);
}

TEST_CASE(string_push_pop_back)
{
    atl::String str;

    // push_back
    str.push_back('a');
    str.push_back('b');
    str.push_back('c');
    ASSERT_EQ(str, atl::String("abc"));
    ASSERT_EQ(str.size(), 3U);

    // pop_back
    str.pop_back();
    ASSERT_EQ(str, atl::String("ab"));
    str.pop_back();
    ASSERT_EQ(str, atl::String("a"));
    str.pop_back();
    ASSERT_TRUE(str.empty());

    // pop_back on empty (should be safe)
    str.pop_back();
    ASSERT_TRUE(str.empty());
}

TEST_CASE(string_append_stringview)
{
    atl::String str("Hello");
    str.append(atl::StringView(" World"));
    ASSERT_EQ(strcmp(str.c_str(), "Hello World"), 0);

    // Append from const char* (implicit atl::StringView conversion)
    str.append(" !!");
    ASSERT_EQ(strcmp(str.c_str(), "Hello World !!"), 0);
}

TEST_CASE(string_operator_plus_stringview)
{
    atl::String str("Hello");

    // operator+ with atl::StringView
    atl::String result = str + atl::StringView(" World");
    ASSERT_EQ(strcmp(result.c_str(), "Hello World"), 0);

    // operator+ with const char* (implicit atl::StringView conversion)
    atl::String result2 = str + " World";
    ASSERT_EQ(strcmp(result2.c_str(), "Hello World"), 0);

    // operator+ with atl::String (implicit atl::StringView conversion)
    atl::String other(" World");
    atl::String result3 = str + other;
    ASSERT_EQ(strcmp(result3.c_str(), "Hello World"), 0);
}

TEST_CASE(string_operator_plus_free_function)
{
    atl::String suffix("_suffix");

    // const char* + atl::String (free function operator+)
    atl::String result = "prefix" + suffix;
    ASSERT_EQ(strcmp(result.c_str(), "prefix_suffix"), 0);

    // chained: const char* + atl::String + atl::String
    atl::String middle("_MID");
    atl::String result2 = "start" + middle + suffix;
    ASSERT_EQ(strcmp(result2.c_str(), "start_MID_suffix"), 0);
}

TEST_CASE(string_operator_plus_equals_stringview)
{
    atl::String str("Hello");

    // operator+= with atl::StringView
    str += atl::StringView(" World");
    ASSERT_EQ(strcmp(str.c_str(), "Hello World"), 0);

    // operator+= with const char* (implicit atl::StringView conversion)
    atl::String str2("Hello");
    str2 += " World";
    ASSERT_EQ(strcmp(str2.c_str(), "Hello World"), 0);
}

TEST_CASE(string_comparison_operators)
{
    atl::String a("abc");
    atl::String b("abd");
    atl::String c("abc");
    atl::String d("ab");
    atl::String empty1;
    atl::String empty2;

    // Equality
    ASSERT_TRUE(a == c);
    ASSERT_FALSE(a == b);
    ASSERT_TRUE(empty1 == empty2);

    // Less than
    ASSERT_TRUE(a < b); // 'c' < 'd'
    ASSERT_FALSE(b < a);
    ASSERT_TRUE(d < a); // "ab" < "abc"
    ASSERT_TRUE(empty1 < a); // empty < non-empty

    // Less than or equal
    ASSERT_TRUE(a <= c);
    ASSERT_TRUE(a <= b);
    ASSERT_FALSE(b <= a);

    // Greater than
    ASSERT_TRUE(b > a);
    ASSERT_FALSE(a > b);
    ASSERT_TRUE(a > empty1);

    // Greater than or equal
    ASSERT_TRUE(a >= c);
    ASSERT_TRUE(b >= a);
    ASSERT_FALSE(a >= b);
}
