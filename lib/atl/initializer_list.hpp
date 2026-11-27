/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#if __has_include(<initializer_list>)
#    include <initializer_list>
#else

#    include <stddef.h>

// NOLINTBEGIN(cert-dcl58-cpp,readability-identifier-naming)
namespace std {

template<class T>
class initializer_list
{
public:
    using value_type = T;
    using reference = const T&;
    using const_reference = const T&;
    using size_type = size_t;
    using iterator = const T*;
    using const_iterator = const T*;

    constexpr initializer_list() noexcept : first(nullptr), length(0) {}

    [[nodiscard]] constexpr const T* begin() const noexcept { return first; }

    [[nodiscard]] constexpr const T* end() const noexcept { return first + length; }

    [[nodiscard]] constexpr size_t size() const noexcept { return length; }

private:
    constexpr initializer_list(const T* first_, size_t length_) noexcept :
        first(first_),
        length(length_)
    {
    }

    const T* first;
    size_t length;
};

template<class T>
constexpr const T* begin(initializer_list<T> init) noexcept
{
    return init.begin();
}

template<class T>
constexpr const T* end(initializer_list<T> init) noexcept
{
    return init.end();
}

} // namespace std

// NOLINTEND(cert-dcl58-cpp,readability-identifier-naming)

#endif
