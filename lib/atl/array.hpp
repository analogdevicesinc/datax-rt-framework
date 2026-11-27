/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <stdlib.h>

#include "atl/fwassert.hpp"
#include "atl/option.hpp"

namespace atl {

template<typename T, size_t N>
struct Array
{
    static_assert(N > 0, "Array size must be greater than zero");

    T elements[N]; // Fixed-size array to hold elements

    // Element access
    [[nodiscard]] constexpr T& operator[](const size_t index)
    {
        assert(index < N);
        return elements[index];
    }

    [[nodiscard]] constexpr const T& operator[](const size_t index) const
    {
        assert(index < N);
        return elements[index];
    }

    [[nodiscard]] constexpr Option<T&> at(const size_t index) noexcept
    {
        if (index >= N) {
            return None;
        }
        return Option<T&>(elements[index]);
    }

    [[nodiscard]] constexpr Option<const T&> at(const size_t index) const noexcept
    {
        if (index >= N) {
            return None;
        }
        return Option<const T&>(elements[index]);
    }

    [[nodiscard]] constexpr size_t size() const noexcept { return N; }

    [[nodiscard]] constexpr bool empty() const noexcept { return N == 0; }

    [[nodiscard]] constexpr T* data() noexcept { return elements; }

    [[nodiscard]] constexpr const T* data() const noexcept { return elements; }

    [[nodiscard]] constexpr T& front() { return elements[0]; }

    [[nodiscard]] constexpr const T& front() const { return elements[0]; }

    [[nodiscard]] constexpr T& back() { return elements[N - 1]; }

    [[nodiscard]] constexpr const T& back() const { return elements[N - 1]; }

    // Iterators
    [[nodiscard]] constexpr T* begin() noexcept { return elements; }

    [[nodiscard]] constexpr const T* begin() const noexcept { return elements; }

    [[nodiscard]] constexpr T* end() noexcept { return elements + N; }

    [[nodiscard]] constexpr const T* end() const noexcept { return elements + N; }

    [[nodiscard]] constexpr const T* cbegin() const noexcept { return elements; }

    [[nodiscard]] constexpr const T* cend() const noexcept { return elements + N; }

    constexpr void fill(const T& value)
    {
        for (size_t i = 0; i < N; i++) {
            elements[i] = value;
        }
    }

    bool operator==(const Array&) const = default;
};

} // namespace atl
