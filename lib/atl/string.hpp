/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <string.h>

#include "atl/fwassert.hpp"
#include "atl/option.hpp"
#include "atl/utility.hpp"

namespace atl {

namespace detail {
    constexpr size_t constexpr_strlen(const char* str) noexcept
    {
        if (atl::is_constant_evaluated()) {
            size_t len = 0;
            if (str) {
                while (str[len]) {
                    ++len;
                }
            }
            return len;
        }

        return str ? strlen(str) : 0;
    }

    constexpr int constexpr_memcmp(const char* lhs, const char* rhs, const size_t count) noexcept
    {
        if (atl::is_constant_evaluated()) {
            for (size_t i = 0; i < count; ++i) {
                if (lhs[i] < rhs[i]) {
                    return -1;
                }
                if (lhs[i] > rhs[i]) {
                    return 1;
                }
            }
            return 0;
        }

        return memcmp(lhs, rhs, count);
    }
} // namespace detail

class String; // forward declaration

constexpr bool is_whitespace(const char c) noexcept
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

/**
 * @brief Non-owning view over a contiguous sequence of characters.
 *
 * StringView does NOT guarantee null-termination. The size() is authoritative.
 * To obtain a null-terminated string, convert to String via to_string().
 *
 * Lifetime: The viewed data must outlive the StringView. This is the caller's
 * responsibility - StringView performs no lifetime tracking.
 */
class StringView
{
    const char* m_data = nullptr;
    size_t m_size = 0;

public:
    static constexpr size_t npos = static_cast<size_t>(-1);

    using const_iterator = const char*;

    constexpr StringView() noexcept = default;

    /// Construct from pointer + length (no null-termination required)
    constexpr StringView(const char* str, size_t len) noexcept : m_data(str), m_size(len) {}

    /// Construct from null-terminated string
    constexpr StringView(const char* str) noexcept :
        m_data(str),
        m_size(detail::constexpr_strlen(str))
    {
    }

    /// Construct from String (non-owning view)
    StringView(const String& s) noexcept;

    [[nodiscard]] constexpr size_t size() const noexcept { return m_size; }

    [[nodiscard]] constexpr bool empty() const noexcept { return m_size == 0; }

    /// Null-termination not guaranteed
    [[nodiscard]] constexpr const char* data() const noexcept { return m_data; }

    [[nodiscard]] constexpr const_iterator begin() const noexcept { return m_data; }

    [[nodiscard]] constexpr const_iterator end() const noexcept { return m_data + m_size; }

    [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return m_data; }

    [[nodiscard]] constexpr const_iterator cend() const noexcept { return m_data + m_size; }

    [[nodiscard]] constexpr const char& operator[](const size_t index) const
    {
        assert(index < m_size);
        return m_data[index];
    }

    [[nodiscard]] constexpr Option<const char&> at(const size_t index) const noexcept
    {
        if (index >= m_size) {
            return None;
        }
        return Option<const char&>{m_data[index]};
    }

    [[nodiscard]] constexpr Option<const char&> front() const noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<const char&>{m_data[0]};
    }

    [[nodiscard]] constexpr Option<const char&> back() const noexcept
    {
        if (m_size == 0) {
            return None;
        }
        return Option<const char&>{m_data[m_size - 1]};
    }

    [[nodiscard]] constexpr Option<StringView>
    substr(size_t pos, size_t count = npos) const noexcept
    {
        if (pos > m_size) {
            return None;
        }
        const size_t actual_count = (count == npos || pos + count > m_size) ? m_size - pos : count;
        return Some(StringView(m_data + pos, actual_count));
    }

    //=========================================================================
    // Search
    //=========================================================================

    [[nodiscard]] constexpr Option<size_t> find(const char ch, size_t start = 0) const noexcept
    {
        if (start >= m_size) {
            return None;
        }
        for (size_t i = start; i < m_size; ++i) {
            if (m_data[i] == ch) {
                return i;
            }
        }
        return None;
    }

    [[nodiscard]] constexpr Option<size_t> find(StringView view, size_t start = 0) const noexcept
    {
        if (view.empty()) {
            return start <= m_size ? Option<size_t>(start) : None;
        }
        if (start >= m_size || view.m_size > m_size - start) {
            return None;
        }
        for (size_t i = start; i <= m_size - view.m_size; ++i) {
            size_t j = 0;
            while (j < view.m_size && m_data[i + j] == view.m_data[j]) {
                ++j;
            }
            if (j == view.m_size) {
                return i;
            }
        }
        return None;
    }

    [[nodiscard]] constexpr Option<size_t> rfind(char ch, size_t start = npos) const noexcept
    {
        if (m_size == 0) {
            return None;
        }
        const size_t search_start = (start == npos || start >= m_size) ? m_size : start + 1;
        for (size_t i = search_start; i > 0; --i) {
            if (m_data[i - 1] == ch) {
                return i - 1;
            }
        }
        return None;
    }

    [[nodiscard]] constexpr Option<size_t>
    rfind(StringView view, size_t start = npos) const noexcept
    {
        if (view.empty()) {
            return start <= m_size ? Option<size_t>(start < m_size ? start : m_size) : None;
        }
        if (view.m_size > m_size) {
            return None;
        }
        const size_t max_start = m_size - view.m_size;
        const size_t search_start = (start == npos || start > max_start) ? max_start : start;
        for (size_t i = search_start + 1; i > 0; --i) {
            size_t pos = i - 1;
            size_t j = 0;
            while (j < view.m_size && m_data[pos + j] == view.m_data[j]) {
                ++j;
            }
            if (j == view.m_size) {
                return pos;
            }
        }
        return None;
    }

    [[nodiscard]] constexpr bool starts_with(const StringView view) const noexcept
    {
        if (view.m_size > m_size) {
            return false;
        }
        for (size_t i = 0; i < view.m_size; ++i) {
            if (m_data[i] != view.m_data[i]) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] constexpr bool starts_with(const char ch) const noexcept
    {
        return m_size > 0 && m_data[0] == ch;
    }

    [[nodiscard]] constexpr bool ends_with(const StringView view) const noexcept
    {
        if (view.m_size > m_size) {
            return false;
        }
        const size_t offset = m_size - view.m_size;
        for (size_t i = 0; i < view.m_size; ++i) {
            if (m_data[offset + i] != view.m_data[i]) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] constexpr bool ends_with(char ch) const noexcept
    {
        return m_size > 0 && m_data[m_size - 1] == ch;
    }

    [[nodiscard]] constexpr bool contains(char ch) const noexcept { return find(ch).is_some(); }

    [[nodiscard]] constexpr bool contains(StringView view) const noexcept
    {
        return find(view).is_some();
    }

    //=========================================================================
    // Trim
    //=========================================================================

    [[nodiscard]] constexpr StringView trim() const noexcept
    {
        if (m_size == 0) {
            return {};
        }
        size_t start = 0;
        while (start < m_size && is_whitespace(m_data[start])) {
            ++start;
        }
        size_t end = m_size;
        while (end > start && is_whitespace(m_data[end - 1])) {
            --end;
        }
        return {m_data + start, end - start};
    }

    [[nodiscard]] constexpr StringView ltrim() const noexcept
    {
        if (m_size == 0) {
            return {};
        }
        size_t start = 0;
        while (start < m_size && is_whitespace(m_data[start])) {
            ++start;
        }
        return {m_data + start, m_size - start};
    }

    [[nodiscard]] constexpr StringView rtrim() const noexcept
    {
        if (m_size == 0) {
            return {};
        }
        size_t end = m_size;
        while (end > 0 && is_whitespace(m_data[end - 1])) {
            --end;
        }
        return {m_data, end};
    }

    //=========================================================================
    // Comparison
    //=========================================================================

    [[nodiscard]] constexpr bool operator==(StringView other) const noexcept
    {
        if (m_size != other.m_size) {
            return false;
        }
        for (size_t i = 0; i < m_size; ++i) {
            if (m_data[i] != other.m_data[i]) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] constexpr bool operator<(StringView other) const noexcept
    {
        size_t min_size = m_size < other.m_size ? m_size : other.m_size;
        for (size_t i = 0; i < min_size; ++i) {
            if (m_data[i] < other.m_data[i]) {
                return true;
            }
            if (m_data[i] > other.m_data[i]) {
                return false;
            }
        }
        return m_size < other.m_size;
    }

    [[nodiscard]] constexpr bool operator<=(StringView other) const noexcept
    {
        return !(other < *this);
    }

    [[nodiscard]] constexpr bool operator>(StringView other) const noexcept
    {
        return other < *this;
    }

    [[nodiscard]] constexpr bool operator>=(StringView other) const noexcept
    {
        return !(*this < other);
    }

    /// Conversion to owned String (allocates, guarantees null-termination)
    [[nodiscard]] String to_string() const;
    [[nodiscard]] explicit operator String() const;

    /// Parse numeric value from StringView (defined in string.cpp)
    template<class T>
    [[nodiscard]] Option<T> parse() const;
};

class String
{
    char* m_data = nullptr;
    size_t m_length = 0;
    size_t m_capacity = 0;

    void grow(const size_t min_capacity)
    {
        const size_t doubled = m_capacity == 0 ? 2 : m_capacity * 2;
        const size_t new_capacity = doubled < min_capacity ? min_capacity : doubled;
        reserve_internal(new_capacity);
    }

    void reserve_internal(const size_t new_capacity)
    {
        char* new_data = new char[new_capacity];
        if (m_data != nullptr) {
            memcpy(new_data, m_data, m_length + 1);
        } else {
            new_data[0] = '\0';
        }
        delete[] m_data;
        m_data = new_data;
        m_capacity = new_capacity;
    }

public:
    static constexpr size_t npos = static_cast<size_t>(-1);

    using iterator = char*;
    using const_iterator = const char*;
    String() = default;

    String(const char* str)
    {
        if (str == nullptr) {
            return;
        }
        m_length = strlen(str);
        if (m_length == 0) {
            return;
        }
        m_capacity = m_length + 1U;
        m_data = new char[m_capacity];
        memcpy(m_data, str, m_capacity);
    }

    String(const char ch, const size_t count) : m_length(count)
    {
        if (count != 0) {
            m_capacity = count + 1;
            m_data = new char[m_capacity];
            for (size_t i = 0; i < count; ++i) {
                m_data[i] = ch;
            }
            m_data[count] = '\0';
        }
    }

    String(const char* str, size_t length)
    {
        if (length == 0) {
            return;
        }
        m_capacity = length + 1U;
        m_data = new char[m_capacity];
        memcpy(m_data, str, length);
        m_data[length] = '\0';
        m_length = length;
    }

    String(const String& other)
    {
        if (other.m_data == nullptr) {
            return;
        }
        m_capacity = other.m_length + 1U;
        m_data = new char[m_capacity];
        memcpy(m_data, other.m_data, m_capacity);
        m_length = other.m_length;
    }

    String(String&& other) noexcept :
        m_data(atl::exchange(other.m_data, nullptr)),
        m_length(atl::exchange(other.m_length, 0U)),
        m_capacity(atl::exchange(other.m_capacity, 0U))
    {
    }

    explicit String(StringView view) : String(view.data(), view.size()) {}

    ~String() { delete[] m_data; }

    String& operator=(const String& other)
    {
        if (this == &other) {
            return *this;
        }

        if (other.m_data == nullptr) {
            m_length = 0;
            if (m_data != nullptr) {
                m_data[0] = '\0';
            }
            return *this;
        }

        const size_t required = other.m_length + 1;
        if (m_capacity >= required) {
            memcpy(m_data, other.m_data, required);
            m_length = other.m_length;
        } else {
            delete[] m_data;
            m_capacity = required;
            m_data = new char[m_capacity];
            memcpy(m_data, other.m_data, required);
            m_length = other.m_length;
        }

        return *this;
    }

    String& operator=(String&& other) noexcept
    {
        if (this != &other) {
            delete[] m_data;
            m_data = atl::exchange(other.m_data, nullptr);
            m_length = atl::exchange(other.m_length, 0U);
            m_capacity = atl::exchange(other.m_capacity, 0U);
        }
        return *this;
    }

    [[nodiscard]] String operator+(StringView view) const
    {
        String result;
        const size_t new_length = m_length + view.size();

        if (new_length > 0U) {
            result.m_capacity = new_length + 1U;
            result.m_data = new char[result.m_capacity];

            if (m_data != nullptr) {
                memcpy(result.m_data, m_data, m_length);
            }
            memcpy(result.m_data + m_length, view.data(), view.size());
            result.m_data[new_length] = '\0';

            result.m_length = new_length;
        }

        return result;
    }

    [[nodiscard]] bool operator==(const String& other) const
    {
        if (m_length == other.m_length) {
            if (m_length == 0) {
                return true;
            }
            if (strncmp(m_data, other.m_data, m_length) == 0) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] bool operator<(const String& other) const
    {
        if (m_data == nullptr && other.m_data == nullptr) {
            return false;
        }
        if (m_data == nullptr) {
            return true;
        }
        if (other.m_data == nullptr) {
            return false;
        }
        return strcmp(m_data, other.m_data) < 0;
    }

    [[nodiscard]] bool operator<=(const String& other) const { return !(other < *this); }

    [[nodiscard]] bool operator>(const String& other) const { return other < *this; }

    [[nodiscard]] bool operator>=(const String& other) const { return !(*this < other); }

    [[nodiscard]] char& operator[](const size_t index)
    {
        assert(index < m_length);
        return m_data[index];
    }

    [[nodiscard]] const char& operator[](const size_t index) const
    {
        assert(index < m_length);
        return m_data[index];
    }

    [[nodiscard]] Option<char&> at(const size_t index) noexcept
    {
        if (index >= m_length) {
            return None;
        }
        return Option<char&>{m_data[index]};
    }

    [[nodiscard]] Option<const char&> at(const size_t index) const noexcept
    {
        if (index >= m_length) {
            return None;
        }
        return Option<const char&>{m_data[index]};
    }

    [[nodiscard]] Option<char&> front() noexcept
    {
        if (m_length == 0) {
            return None;
        }
        return Option<char&>{m_data[0]};
    }

    [[nodiscard]] Option<const char&> front() const noexcept
    {
        if (m_length == 0) {
            return None;
        }
        return Option<const char&>{m_data[0]};
    }

    [[nodiscard]] Option<char&> back() noexcept
    {
        if (m_length == 0) {
            return None;
        }
        return Option<char&>{m_data[m_length - 1]};
    }

    [[nodiscard]] Option<const char&> back() const noexcept
    {
        if (m_length == 0) {
            return None;
        }
        return Option<const char&>{m_data[m_length - 1]};
    }

    [[nodiscard]] size_t size() const noexcept { return m_length; }

    [[nodiscard]] bool empty() const noexcept { return m_length == 0; }

    [[nodiscard]] size_t capacity() const noexcept { return m_capacity; }

    void reserve(const size_t n)
    {
        const size_t required = n + 1;
        if (required <= m_capacity) {
            return;
        }
        reserve_internal(required);
    }

    void shrink_to_fit()
    {
        if (m_length == 0) {
            delete[] m_data;
            m_data = nullptr;
            m_capacity = 0;
            return;
        }
        const size_t required = m_length + 1;
        if (m_capacity == required) {
            return;
        }
        char* new_data = new char[required];
        memcpy(new_data, m_data, required);
        delete[] m_data;
        m_data = new_data;
        m_capacity = required;
    }

    [[nodiscard]] bool starts_with(const StringView view) const noexcept
    {
        return StringView(*this).starts_with(view);
    }

    [[nodiscard]] bool ends_with(const StringView view) const noexcept
    {
        return StringView(*this).ends_with(view);
    }

    [[nodiscard]] bool contains(const char ch) const noexcept
    {
        return StringView(*this).contains(ch);
    }

    [[nodiscard]] bool contains(StringView view) const { return StringView(*this).contains(view); }

    [[nodiscard]] const char* c_str() const { return m_data != nullptr ? m_data : ""; }

    void clear() noexcept
    {
        m_length = 0;
        if (m_data != nullptr) {
            m_data[0] = '\0';
        }
    }

    [[nodiscard]] Option<StringView> substr(size_t pos, size_t len = npos) const
    {
        return StringView(*this).substr(pos, len);
    }

    [[nodiscard]] Option<size_t> find(char ch, size_t start = 0) const
    {
        return StringView(*this).find(ch, start);
    }

    [[nodiscard]] Option<size_t> find(StringView view, size_t start = 0) const
    {
        return StringView(*this).find(view, start);
    }

    [[nodiscard]] Option<size_t> rfind(char ch, size_t start = npos) const
    {
        return StringView(*this).rfind(ch, start);
    }

    [[nodiscard]] Option<size_t> rfind(StringView view, size_t start = npos) const
    {
        return StringView(*this).rfind(view, start);
    }

    String& append(StringView view)
    {
        if (view.empty()) {
            return *this;
        }

        const size_t new_length = m_length + view.size();

        if (view.size() >= m_capacity - m_length) {
            grow(new_length + 1);
        }

        memcpy(m_data + m_length, view.data(), view.size());
        m_length = new_length;
        m_data[m_length] = '\0';
        return *this;
    }

    String& operator+=(StringView view) { return append(view); }

    void push_back(char ch)
    {
        const size_t required = m_length + 2; // +1 for char, +1 for null
        if (required > m_capacity) {
            grow(required);
        }
        m_data[m_length] = ch;
        ++m_length;
        m_data[m_length] = '\0';
    }

    void pop_back()
    {
        if (m_length > 0) {
            --m_length;
            m_data[m_length] = '\0';
        }
    }

    [[nodiscard]] StringView trim() const noexcept { return StringView(*this).trim(); }

    [[nodiscard]] StringView ltrim() const noexcept { return StringView(*this).ltrim(); }

    [[nodiscard]] StringView rtrim() const noexcept { return StringView(*this).rtrim(); }

    [[nodiscard]] iterator begin() { return m_data; }

    [[nodiscard]] iterator end() { return m_data + m_length; }

    [[nodiscard]] const_iterator begin() const { return m_data; }

    [[nodiscard]] const_iterator end() const { return m_data + m_length; }

    [[nodiscard]] const_iterator cbegin() const { return m_data; }

    [[nodiscard]] const_iterator cend() const { return m_data + m_length; }

    /// Parse numeric value - delegates to StringView::parse
    template<class T>
    [[nodiscard]] Option<T> parse() const
    {
        return StringView(*this).parse<T>();
    }

    [[nodiscard]] static String from(float value);
    [[nodiscard]] static String from(double value);
    [[nodiscard]] static String from(int8_t value);
    [[nodiscard]] static String from(int16_t value);
    [[nodiscard]] static String from(int32_t value);
    [[nodiscard]] static String from(int64_t value);
    [[nodiscard]] static String from(uint8_t value);
    [[nodiscard]] static String from(uint16_t value);
    [[nodiscard]] static String from(uint32_t value);
    [[nodiscard]] static String from(uint64_t value);

    // size_t overload - only enabled when size_t is distinct from fixed-width types
    template<typename T = size_t>
        requires(
            atl::is_same_v<T, size_t> && !atl::is_same_v<size_t, uint32_t>
            && !atl::is_same_v<size_t, uint64_t>
        )
    [[nodiscard]] static String from(T value)
    {
        return from(static_cast<uint64_t>(value));
    }
};

[[nodiscard]] inline String operator+(const char* lhs, const String& rhs)
{
    return String(lhs) + StringView(rhs);
}

} // namespace atl
