/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>

#include "atl/fwassert.hpp"
#include "atl/option.hpp"
#include "atl/type_traits.hpp"

namespace atl {

inline constexpr size_t dynamic_extent = static_cast<size_t>(-1);

// Primary template: fixed-extent Span<T, N> — stores only T* m_data
template<typename T, size_t Extent = dynamic_extent>
class Span
{
public:
    using element_type = T;
    using value_type = remove_cv_t<T>;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using iterator = T*;
    using const_iterator = const T*;

    static constexpr size_t extent = Extent;

    // --- Constructors ---

    constexpr Span() = delete;

    constexpr Span(pointer ptr, size_type count) noexcept : m_data(ptr) { assert(count == Extent); }

    constexpr Span(pointer first, pointer last) noexcept : m_data(first)
    {
        assert(static_cast<size_type>(last - first) == Extent);
    }

    template<size_t N>
        requires(N == Extent)
    constexpr Span(T (&arr)[N]) noexcept : m_data(arr)
    {
    }

    template<typename C>
        requires(
            !is_array_v<remove_cvref_t<C>> && !is_same_v<remove_cvref_t<C>, Span>
            && is_convertible_v<decltype(declval<C&>().data()), T*>
        )
    constexpr explicit Span(C& cont) noexcept : m_data(cont.data())
    {
        assert(cont.size() >= Extent);
    }

    template<typename U, size_t M>
        requires((M == dynamic_extent || M == Extent) && is_convertible_v<U*, T*>)
    constexpr Span(const Span<U, M>& other) noexcept : m_data(other.data())
    {
        assert(other.size() >= Extent);
    }

    // --- Element access ---

    [[nodiscard]] constexpr reference operator[](size_type idx) const noexcept
    {
        assert(idx < Extent);
        return m_data[idx];
    }

    [[nodiscard]] constexpr Option<T&> at(size_type idx) const noexcept
    {
        if (idx >= Extent) {
            return None;
        }
        return Option<T&>(m_data[idx]);
    }

    [[nodiscard]] constexpr reference front() const noexcept
    {
        static_assert(Extent > 0, "front() on empty span");
        return m_data[0];
    }

    [[nodiscard]] constexpr reference back() const noexcept
    {
        static_assert(Extent > 0, "back() on empty span");
        return m_data[Extent - 1];
    }

    [[nodiscard]] constexpr pointer data() const noexcept { return m_data; }

    // --- Observers ---

    [[nodiscard]] constexpr size_type size() const noexcept { return Extent; }

    [[nodiscard]] constexpr size_type size_bytes() const noexcept
    {
        return Extent * sizeof(element_type);
    }

    [[nodiscard]] constexpr bool empty() const noexcept { return Extent == 0; }

    // --- Sub-views (compile-time -> fixed span) ---

    template<size_t Count>
    [[nodiscard]] constexpr Span<T, Count> first() const noexcept
    {
        static_assert(Count <= Extent, "Count exceeds span extent");
        return Span<T, Count>(m_data, Count);
    }

    template<size_t Count>
    [[nodiscard]] constexpr Span<T, Count> last() const noexcept
    {
        static_assert(Count <= Extent, "Count exceeds span extent");
        return Span<T, Count>(m_data + (Extent - Count), Count);
    }

    template<size_t Offset, size_t Count = dynamic_extent>
    [[nodiscard]] constexpr auto subspan() const noexcept
    {
        static_assert(Offset <= Extent, "Offset exceeds span extent");
        if constexpr (Count == dynamic_extent) {
            return Span<T, Extent - Offset>(m_data + Offset, Extent - Offset);
        } else {
            static_assert(Count <= Extent - Offset, "Offset + Count exceeds span extent");
            return Span<T, Count>(m_data + Offset, Count);
        }
    }

    // --- Sub-views (runtime -> dynamic span) ---

    [[nodiscard]] constexpr Span<T> first(size_type count) const noexcept
    {
        assert(count <= Extent);
        return Span<T>(m_data, count);
    }

    [[nodiscard]] constexpr Span<T> last(size_type count) const noexcept
    {
        assert(count <= Extent);
        return Span<T>(m_data + (Extent - count), count);
    }

    [[nodiscard]] constexpr Span<T>
    subspan(size_type offset, size_type count = dynamic_extent) const noexcept
    {
        assert(offset <= Extent);
        const auto remaining = Extent - offset;
        if (count == dynamic_extent) {
            return Span<T>(m_data + offset, remaining);
        }
        assert(count <= remaining);
        return Span<T>(m_data + offset, count);
    }

    // --- Iterators ---

    [[nodiscard]] constexpr iterator begin() const noexcept { return m_data; }

    [[nodiscard]] constexpr iterator end() const noexcept { return m_data + Extent; }

    [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return m_data; }

    [[nodiscard]] constexpr const_iterator cend() const noexcept { return m_data + Extent; }

private:
    pointer m_data = nullptr;
};

// Dynamic-extent specialization: Span<T, dynamic_extent> — stores T* + size_t
template<typename T>
class Span<T, dynamic_extent>
{
public:
    using element_type = T;
    using value_type = remove_cv_t<T>;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using pointer = T*;
    using const_pointer = const T*;
    using reference = T&;
    using const_reference = const T&;
    using iterator = T*;
    using const_iterator = const T*;

    static constexpr size_t extent = dynamic_extent;

    // --- Constructors ---

    constexpr Span() noexcept = default;

    constexpr Span(pointer ptr, size_type count) noexcept : m_data(ptr), m_size(count) {}

    constexpr Span(pointer first, pointer last) noexcept :
        m_data(first),
        m_size(static_cast<size_type>(last - first))
    {
    }

    template<size_t N>
    constexpr Span(T (&arr)[N]) noexcept : m_data(arr), m_size(N)
    {
    }

    template<typename C>
        requires(!is_array_v<remove_cvref_t<C>> && !is_same_v<remove_cvref_t<C>, Span>
                 && is_convertible_v<decltype(declval<C&>().data()), T*>)
    constexpr Span(C& cont) noexcept : m_data(cont.data()), m_size(cont.size())
    {
    }

    template<typename U, size_t M>
        requires(is_convertible_v<U*, T*>)
    constexpr Span(const Span<U, M>& other) noexcept : m_data(other.data()), m_size(other.size())
    {
    }

    // --- Element access ---

    [[nodiscard]] constexpr reference operator[](size_type idx) const noexcept
    {
        assert(idx < m_size);
        return m_data[idx];
    }

    [[nodiscard]] constexpr Option<T&> at(size_type idx) const noexcept
    {
        if (idx >= m_size) {
            return None;
        }
        return Option<T&>(m_data[idx]);
    }

    [[nodiscard]] constexpr reference front() const noexcept
    {
        assert(m_size > 0);
        return m_data[0];
    }

    [[nodiscard]] constexpr reference back() const noexcept
    {
        assert(m_size > 0);
        return m_data[m_size - 1];
    }

    [[nodiscard]] constexpr pointer data() const noexcept { return m_data; }

    // --- Observers ---

    [[nodiscard]] constexpr size_type size() const noexcept { return m_size; }

    [[nodiscard]] constexpr size_type size_bytes() const noexcept
    {
        return m_size * sizeof(element_type);
    }

    [[nodiscard]] constexpr bool empty() const noexcept { return m_size == 0; }

    // --- Sub-views (compile-time -> fixed span) ---

    template<size_t Count>
    [[nodiscard]] constexpr Span<T, Count> first() const noexcept
    {
        assert(Count <= m_size);
        return Span<T, Count>(m_data, Count);
    }

    template<size_t Count>
    [[nodiscard]] constexpr Span<T, Count> last() const noexcept
    {
        assert(Count <= m_size);
        return Span<T, Count>(m_data + (m_size - Count), Count);
    }

    template<size_t Offset, size_t Count = dynamic_extent>
    [[nodiscard]] constexpr auto subspan() const noexcept
    {
        assert(Offset <= m_size);
        if constexpr (Count == dynamic_extent) {
            return Span<T>(m_data + Offset, m_size - Offset);
        } else {
            assert(Count <= m_size - Offset);
            return Span<T, Count>(m_data + Offset, Count);
        }
    }

    // --- Sub-views (runtime -> dynamic span) ---

    [[nodiscard]] constexpr Span<T> first(size_type count) const noexcept
    {
        assert(count <= m_size);
        return Span<T>(m_data, count);
    }

    [[nodiscard]] constexpr Span<T> last(size_type count) const noexcept
    {
        assert(count <= m_size);
        return Span<T>(m_data + (m_size - count), count);
    }

    [[nodiscard]] constexpr Span<T>
    subspan(size_type offset, size_type count = dynamic_extent) const noexcept
    {
        assert(offset <= m_size);
        const auto remaining = m_size - offset;
        if (count == dynamic_extent) {
            return Span<T>(m_data + offset, remaining);
        }
        assert(count <= remaining);
        return Span<T>(m_data + offset, count);
    }

    // --- Iterators ---

    [[nodiscard]] constexpr iterator begin() const noexcept { return m_data; }

    [[nodiscard]] constexpr iterator end() const noexcept { return m_data + m_size; }

    [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return m_data; }

    [[nodiscard]] constexpr const_iterator cend() const noexcept { return m_data + m_size; }

private:
    pointer m_data = nullptr;
    size_type m_size = 0;
};

// --- CTAD deduction guides ---
template<typename T, size_t N>
Span(T (&)[N]) -> Span<T, N>;
template<typename T>
Span(T*, size_t) -> Span<T>;

} // namespace atl
