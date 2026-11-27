/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/type_traits.hpp"

/// Placement new operator (global scope, mirrors <new>)
#ifndef __GLIBCXX__
inline void* operator new(decltype(sizeof(0)), void* ptr) noexcept
{
    return ptr;
}
#else
#    include <new>
#endif

namespace atl {

//=============================================================================
// in_place_t - Tag for in-place construction
//=============================================================================

struct in_place_t
{
    explicit in_place_t() = default;
};

inline constexpr in_place_t in_place{};

//=============================================================================
// move - Cast to rvalue reference
//=============================================================================

template<typename T>
inline constexpr remove_reference_t<T>&& move(T&& t) noexcept
{
    return static_cast<remove_reference_t<T>&&>(t);
}

//=============================================================================
// forward - Perfect forwarding
//=============================================================================

template<typename T>
inline constexpr T&& forward(remove_reference_t<T>& t) noexcept
{
    return static_cast<T&&>(t);
}

template<typename T>
inline constexpr T&& forward(remove_reference_t<T>&& t) noexcept
{
    return static_cast<T&&>(t);
}

//=============================================================================
// swap - Exchange values of two objects
//=============================================================================

template<typename T>
constexpr void swap(T& a, T& b) noexcept
{
    T temp = move(a);
    a = move(b);
    b = move(temp);
}

//=============================================================================
// exchange - Replace value and return old value
//=============================================================================

template<typename T, typename U = T>
constexpr T exchange(T& obj, U&& new_val)
{
    T old_val = move(obj);
    obj = static_cast<T>(forward<U>(new_val));
    return old_val;
}

//=============================================================================
// Pair
//=============================================================================

template<typename T1, typename T2>
struct Pair
{
    [[no_unique_address]] T1 first;
    [[no_unique_address]] T2 second;

    constexpr Pair() = default;
    constexpr Pair(const Pair&) = default;
    constexpr Pair(Pair&&) = default;
    constexpr Pair& operator=(const Pair&) = default;
    constexpr Pair& operator=(Pair&&) = default;

    template<typename U1, typename U2>
    constexpr Pair(U1&& f, U2&& s) : first(forward<U1>(f)), second(forward<U2>(s))
    {
    }

    template<typename U1, typename... Args>
    constexpr Pair(U1&& f, in_place_t, Args&&... args) :
        first(forward<U1>(f)),
        second(forward<Args>(args)...)
    {
    }

    constexpr bool operator==(const Pair& other) const
    {
        return first == other.first && second == other.second;
    }

    constexpr bool operator<(const Pair& other) const
    {
        if (first < other.first) {
            return true;
        }
        if (other.first < first) {
            return false;
        }
        return second < other.second;
    }

    constexpr bool operator<=(const Pair& other) const { return !(other < *this); }

    constexpr bool operator>(const Pair& other) const { return other < *this; }

    constexpr bool operator>=(const Pair& other) const { return !(*this < other); }
};

template<typename T1, typename T2>
constexpr auto make_pair(T1&& first, T2&& second)
{
    return Pair<remove_reference_t<T1>, remove_reference_t<T2>>{
        forward<T1>(first), forward<T2>(second)
    };
}

//=============================================================================
// is_constant_evaluated - detect compile-time evaluation context
//=============================================================================

constexpr bool is_constant_evaluated() noexcept
{
    return __builtin_is_constant_evaluated();
}

} // namespace atl
