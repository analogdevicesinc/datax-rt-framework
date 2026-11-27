/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/string.hpp"
#include "atl/vector.hpp"

namespace atl {

/**
 * @brief Iterator for lazy splitting without allocation
 *
 * Supports both traditional and range-based for loops:
 *
 *   // Range-based (preferred)
 *   for (auto part : SplitIterator(str, ',')) {
 *       // process part...
 *   }
 *
 *   // Traditional
 *   for (auto it = SplitIterator(str, ','); it; ++it) {
 *       StringView part = *it;
 *       // process part...
 *   }
 */
class SplitIterator
{
    /** @brief Sentinel type for SplitIterator end comparison */
    struct SplitSentinel
    {};

public:
    SplitIterator(StringView str, char delim) : m_str(str), m_delim(delim), m_pos(0), m_end(false)
    {
        advance_to_next();
    }

    SplitIterator(const String& str, char delim) : SplitIterator(StringView(str), delim) {}

    SplitIterator(const char* str, char delim) : SplitIterator(StringView(str), delim) {}

    /** @brief Check if iterator is valid (not at end) */
    explicit operator bool() const { return !m_end; }

    /** @brief Get current part */
    StringView operator*() const { return m_current; }

    /** @brief Advance to next part */
    SplitIterator& operator++()
    {
        if (!m_end) {
            m_pos = m_next_start;
            advance_to_next();
        }
        return *this;
    }

    /** @brief Compare with sentinel for range-based for loop */
    bool operator!=(SplitSentinel) const { return !m_end; }

    /** @brief Return iterator at current position for range-based for loop */
    [[nodiscard]] SplitIterator begin() const { return *this; }

    /** @brief Return sentinel for range-based for loop */
    [[nodiscard]] SplitSentinel end() const { return {}; }

    /**
     * @brief Split into caller-provided fixed array (zero heap allocation)
     *
     * @param str String to split
     * @param delim Delimiter character
     * @param out Output array of StringView
     * @param max_parts Maximum parts to store (array size)
     * @return Number of parts found (may exceed max_parts if input has more)
     *
     * Usage:
     *   StringView parts[4];
     *   size_t n = SplitIterator::to_array("a,b,c", ',', parts, 4);
     *   // n=3, parts[0]="a", parts[1]="b", parts[2]="c"
     */
    static size_t to_array(StringView str, char delim, StringView* out, size_t max_parts)
    {
        size_t count = 0;

        for (auto part : SplitIterator(str, delim)) {
            if (count < max_parts) {
                out[count] = part;
            }
            ++count;
        }

        return count;
    }

    static size_t to_array(const String& str, char delim, StringView* out, size_t max_parts)
    {
        return to_array(StringView(str), delim, out, max_parts);
    }

    /**
     * @brief Split returning Vector of StringView
     *
     * Allocates only the vector storage, not the string data.
     */
    static Vector<StringView> to_view(StringView str, char delim)
    {
        Vector<StringView> result;

        for (auto part : SplitIterator(str, delim)) {
            result.push_back(part);
        }

        return result;
    }

    static Vector<StringView> to_view(const String& str, char delim)
    {
        return to_view(StringView(str), delim);
    }

    /**
     * @brief Split returning Vector of String
     *
     * Use when you need owned strings that outlive the source.
     * For parsing within a function scope, prefer to_array() or to_view().
     */
    static Vector<String> to_strings(const String& str, char delim)
    {
        Vector<String> result;

        for (auto part : SplitIterator(str, delim)) {
            result.push_back(part.to_string());
        }

        return result;
    }

private:
    void advance_to_next()
    {
        if (m_pos > m_str.size()) {
            m_end = true;
            return;
        }

        size_t start = m_pos;
        size_t i = m_pos;

        while (i < m_str.size() && m_str[i] != m_delim) {
            ++i;
        }

        // substr returns Option<StringView>, but we know start is valid
        // since m_pos <= m_str.size() at this point
        auto sub = m_str.substr(start, i - start);
        m_current = sub.is_some() ? sub.get_unsafe() : StringView();
        m_next_start = i + 1; // skip delimiter
    }

    StringView m_str;
    char m_delim;
    size_t m_pos;
    size_t m_next_start;
    StringView m_current;
    bool m_end;
};

} // namespace atl
