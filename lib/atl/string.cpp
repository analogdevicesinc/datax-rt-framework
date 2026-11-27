/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/string.hpp"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// Auto-detect strtof/strtod availability at compile time
// Can be overridden by defining DXRT_HAS_STRTOF/DXRT_HAS_STRTOD before this file
#if !defined(DXRT_HAS_STRTOF) && !defined(DXRT_HAS_STRTOD)
#    if defined(__NEWLIB__) && defined(_NANO_FORMATTED_IO)
// newlib-nano lacks strtof/strtod
#        define DXRT_HAS_STRTOF 0
#        define DXRT_HAS_STRTOD 0
#    elif defined(__NEWLIB__)
// Full newlib has strtof/strtod
#        define DXRT_HAS_STRTOF 1
#        define DXRT_HAS_STRTOD 1
#    elif defined(__GLIBC__) || defined(__APPLE__) || defined(_WIN32)
// Standard desktop platforms have strtof/strtod
#        define DXRT_HAS_STRTOF 1
#        define DXRT_HAS_STRTOD 1
#    else
// Unknown platform - conservative default
#        define DXRT_HAS_STRTOF 0
#        define DXRT_HAS_STRTOD 0
#    endif
#endif

// Auto-detect float printf support
#if !defined(DXRT_HAS_FLOAT_PRINTF)
#    if defined(__GLIBC__) || defined(__APPLE__) || defined(_WIN32)
#        define DXRT_HAS_FLOAT_PRINTF 1
#    elif defined(__XTENSA__) || defined(__xtensa__)
// Xtensa minimal libc lacks float printf
#        define DXRT_HAS_FLOAT_PRINTF 0
#    else
#        define DXRT_HAS_FLOAT_PRINTF 1
#    endif
#endif

namespace atl {

// Fallback float parsing implementation
#if !DXRT_HAS_STRTOF || !DXRT_HAS_STRTOD
template<class T>
[[maybe_unused]] static constexpr Option<T> parse_float_fallback(const char* str)
{
    bool negative = false;
    if (*str == '-') {
        negative = true;
        ++str;
    } else if (*str == '+') {
        ++str;
    }

    const bool has_integer_part = (*str >= '0' && *str <= '9');

    T result = 0;
    while (*str >= '0' && *str <= '9') {
        result = result * static_cast<T>(10) + static_cast<T>(*str - '0');
        ++str;
    }

    if (*str == '.') {
        ++str;
        bool has_fraction_part = (*str >= '0' && *str <= '9');
        if (!has_integer_part && !has_fraction_part) {
            return None;
        }

        T fraction = 0;
        T divisor = 1;
        while (*str >= '0' && *str <= '9') {
            fraction = fraction * static_cast<T>(10) + static_cast<T>(*str - '0');
            divisor *= static_cast<T>(10);
            ++str;
        }
        result += fraction / divisor;
    } else if (!has_integer_part) {
        return None;
    }

    if (*str == 'e' || *str == 'E') {
        ++str;
        bool exp_negative = false;
        if (*str == '-') {
            exp_negative = true;
            ++str;
        } else if (*str == '+') {
            ++str;
        }

        if (*str < '0' || *str > '9') {
            return None;
        }

        int exponent = 0;
        while (*str >= '0' && *str <= '9') {
            exponent = exponent * 10 + (*str - '0');
            if (exponent > 308) {
                return None;
            }
            ++str;
        }

        T multiplier = 1;
        for (int i = 0; i < exponent; ++i) {
            multiplier *= static_cast<T>(10);
        }

        if (exp_negative) {
            result /= multiplier;
        } else {
            result *= multiplier;
        }
    }

    if (*str != '\0') {
        return None;
    }

    return negative ? -result : result;
}
#endif

// ============================================================================
// CParsing (input is already trimmed and null-terminated)
// ============================================================================
static Option<float> parse_float_impl(const char* data)
{
#if defined(DXRT_HAS_STRTOF) && DXRT_HAS_STRTOF
    char* end;
    float val = strtof(data, &end);
    if (end == data || *end != '\0') {
        return None;
    }
    return val;
#else
    return parse_float_fallback<float>(data);
#endif
}

static Option<double> parse_double_impl(const char* data)
{
#if defined(DXRT_HAS_STRTOD) && DXRT_HAS_STRTOD
    char* end;
    double val = strtod(data, &end);
    if (end == data || *end != '\0') {
        return None;
    }
    return val;
#else
    return parse_float_fallback<double>(data);
#endif
}

template<typename T>
static Option<T> parse_signed_impl(const char* data)
{
    char* end;
    errno = 0;
    if constexpr (atl::is_same_v<T, int64_t>) {
        const auto val = strtoll(data, &end, 10);
        if (end == data || *end != '\0' || errno == ERANGE) {
            return None;
        }
        return static_cast<T>(val);
    }

    const auto val = strtol(data, &end, 10);
    if (end == data || *end != '\0' || errno == ERANGE) {
        return None;
    }
    if constexpr (atl::is_same_v<T, int8_t>) {
        if (val < INT8_MIN || val > INT8_MAX) {
            return None;
        }
    } else if constexpr (atl::is_same_v<T, int16_t>) {
        if (val < INT16_MIN || val > INT16_MAX) {
            return None;
        }
    } else if constexpr (atl::is_same_v<T, int32_t>) {
        if (val < INT32_MIN || val > INT32_MAX) {
            return None;
        }
    }
    return static_cast<T>(val);
}

template<typename T>
static Option<T> parse_unsigned_impl(const char* data)
{
    if (*data == '-') {
        return None;
    }
    char* end;
    errno = 0;
    if constexpr (atl::is_same_v<T, uint64_t>) {
        const auto val = strtoull(data, &end, 10);
        if (end == data || *end != '\0' || errno == ERANGE) {
            return None;
        }
        return static_cast<T>(val);
    }

    const auto val = strtoul(data, &end, 10);
    if (end == data || *end != '\0' || errno == ERANGE) {
        return None;
    }
    if constexpr (atl::is_same_v<T, uint8_t>) {
        if (val > UINT8_MAX) {
            return None;
        }
    } else if constexpr (atl::is_same_v<T, uint16_t>) {
        if (val > UINT16_MAX) {
            return None;
        }
    } else if constexpr (atl::is_same_v<T, uint32_t>) {
        if (val > UINT32_MAX) {
            return None;
        }
    }
    return static_cast<T>(val);
}

// ============================================================================
// StringView::parse implementations
// Uses stack buffer to null-terminate without heap allocation
// ============================================================================

// Max numeric literal sizes (without whitespace):
// - int64_t min: "-9223372036854775808" = 20 chars
// - uint64_t max: "18446744073709551615" = 20 chars
// - double scientific: "-1.7976931348623157e+308" = ~24 chars
static constexpr size_t PARSE_BUFFER_SIZE = 32;

template<class T>
Option<T> StringView::parse() const
{
    auto trimmed_str = this->trim();
    if (trimmed_str.empty() || trimmed_str.size() >= PARSE_BUFFER_SIZE) {
        return None;
    }
    char buf[PARSE_BUFFER_SIZE];

    for (size_t i = 0; i < trimmed_str.size(); ++i) {
        buf[i] = trimmed_str.data()[i];
    }
    buf[trimmed_str.size()] = '\0';

    if constexpr (atl::is_same_v<T, float>) { // NOLINT(bugprone-branch-clone)
        return parse_float_impl(buf);
    } else if constexpr (atl::is_same_v<T, double>) {
        return parse_double_impl(buf);
    } else if constexpr (
        atl::is_same_v<T, int8_t> || atl::is_same_v<T, int16_t> || atl::is_same_v<T, int32_t>
        || atl::is_same_v<T, int64_t>
    ) {
        return parse_signed_impl<T>(buf);
    } else {
        return parse_unsigned_impl<T>(buf);
    }
}

// Explicit instantiations
template Option<float> StringView::parse<float>() const;
template Option<double> StringView::parse<double>() const;
template Option<int8_t> StringView::parse<int8_t>() const;
template Option<int16_t> StringView::parse<int16_t>() const;
template Option<int32_t> StringView::parse<int32_t>() const;
template Option<int64_t> StringView::parse<int64_t>() const;
template Option<uint8_t> StringView::parse<uint8_t>() const;
template Option<uint16_t> StringView::parse<uint16_t>() const;
template Option<uint32_t> StringView::parse<uint32_t>() const;
template Option<uint64_t> StringView::parse<uint64_t>() const;

// ============================================================================
// String::from overloads
// ============================================================================
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-nonliteral"

template<typename T>
static String format_value(const char* fmt, T value)
{
    constexpr size_t BUFFER_SIZE = 64;
    char buf[BUFFER_SIZE];
    int len = snprintf(buf, sizeof(buf), fmt, value);
    if (len < 0) {
        return {};
    }
    size_t actual_len =
        static_cast<size_t>(len) < BUFFER_SIZE ? static_cast<size_t>(len) : BUFFER_SIZE - 1;
    return {buf, actual_len};
}

#pragma GCC diagnostic pop

// Fallback float-to-string conversion for platforms without float printf
#if !DXRT_HAS_FLOAT_PRINTF
template<typename T>
static String format_float_fallback(T value)
{
    constexpr size_t BUFFER_SIZE = 32;
    char buf[BUFFER_SIZE];
    size_t pos = 0;

    // Handle negative
    if (value < 0) {
        buf[pos++] = '-';
        value = -value;
    }

    // Extract integer part
    auto int_part = static_cast<uint64_t>(value);
    T frac_part = value - static_cast<T>(int_part);

    // Convert integer part to string (reversed)
    char int_buf[21];
    size_t int_len = 0;
    if (int_part == 0) {
        int_buf[int_len++] = '0';
    } else {
        while (int_part > 0) {
            int_buf[int_len++] = '0' + static_cast<char>(int_part % 10);
            int_part /= 10;
        }
    }

    // Copy integer part (reverse order)
    for (size_t i = int_len; i > 0 && pos < BUFFER_SIZE - 1; --i) {
        buf[pos++] = int_buf[i - 1];
    }

    // Add decimal point and fractional digits (6 digits precision)
    if (pos < BUFFER_SIZE - 1) {
        buf[pos++] = '.';
    }

    constexpr int PRECISION = 6;
    for (int i = 0; i < PRECISION && pos < BUFFER_SIZE - 1; ++i) {
        frac_part *= static_cast<T>(10);
        int digit = static_cast<int>(frac_part);
        buf[pos++] = '0' + static_cast<char>(digit);
        frac_part -= static_cast<T>(digit);
    }

    // Trim trailing zeros (but keep at least one decimal digit)
    while (pos > 2 && buf[pos - 1] == '0' && buf[pos - 2] != '.') {
        --pos;
    }

    buf[pos] = '\0';
    return String(buf, pos);
}

String String::from(float value)
{
    return format_float_fallback(value);
}

String String::from(double value)
{
    return format_float_fallback(value);
}
#else
String String::from(float value)
{
    return format_value("%g", static_cast<double>(value));
}

String String::from(double value)
{
    return format_value("%g", value);
}
#endif
String String::from(int8_t value)
{
    return format_value("%d", static_cast<int>(value));
}

String String::from(int16_t value)
{
    return format_value("%d", static_cast<int>(value));
}

String String::from(int32_t value)
{
    return format_value("%ld", static_cast<long>(value));
}

String String::from(int64_t value)
{
    return format_value("%lld", static_cast<long long>(value));
}

String String::from(uint8_t value)
{
    return format_value("%u", static_cast<unsigned int>(value));
}

String String::from(uint16_t value)
{
    return format_value("%u", static_cast<unsigned int>(value));
}

String String::from(uint32_t value)
{
    return format_value("%lu", static_cast<unsigned long>(value));
}

String String::from(uint64_t value)
{
    return format_value("%llu", static_cast<unsigned long long>(value));
}

StringView::StringView(const String& s) noexcept : m_data(s.c_str()), m_size(s.size()) {}

String StringView::to_string() const
{
    if (m_data == nullptr || m_size == 0) {
        return {};
    }
    return {m_data, m_size};
}

StringView::operator String() const
{
    return to_string();
}

} // namespace atl
