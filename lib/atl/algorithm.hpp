/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

namespace atl {

//=============================================================================
// max - Returns the greater of two values
//=============================================================================

/**
 * @brief Returns the greater of two values
 * @tparam T Type supporting operator<
 * @param a First value
 * @param b Second value
 * @return Reference to the greater value (b if equal)
 */
template<typename T>
constexpr const T& max(const T& a, const T& b)
{
    return (a < b) ? b : a;
}

/**
 * @brief Returns the greater of two values using a custom comparator
 * @tparam T Value type
 * @tparam Compare Comparator type with signature bool(const T&, const T&)
 * @param a First value
 * @param b Second value
 * @param comp Comparator function (returns true if first arg is less than second)
 * @return Reference to the greater value
 */
template<typename T, typename Compare>
constexpr const T& max(const T& a, const T& b, Compare comp)
{
    return comp(a, b) ? b : a;
}

//=============================================================================
// min - Returns the smaller of two values
//=============================================================================

/**
 * @brief Returns the smaller of two values
 * @tparam T Type supporting operator<
 * @param a First value
 * @param b Second value
 * @return Reference to the smaller value (a if equal)
 */
template<typename T>
constexpr const T& min(const T& a, const T& b)
{
    return (b < a) ? b : a;
}

/**
 * @brief Returns the smaller of two values using a custom comparator
 * @tparam T Value type
 * @tparam Compare Comparator type with signature bool(const T&, const T&)
 * @param a First value
 * @param b Second value
 * @param comp Comparator function (returns true if first arg is less than second)
 * @return Reference to the smaller value
 */
template<typename T, typename Compare>
constexpr const T& min(const T& a, const T& b, Compare comp)
{
    return comp(b, a) ? b : a;
}

//=============================================================================
// clamp - Clamps a value to a range [lo, hi]
//=============================================================================

/**
 * @brief Clamps a value between a minimum and maximum
 * @tparam T Type supporting operator<
 * @param v Value to clamp
 * @param lo Lower bound
 * @param hi Upper bound
 * @return lo if v < lo, hi if v > hi, otherwise v
 * @note Behavior is undefined if lo > hi
 */
template<typename T>
constexpr const T& clamp(const T& v, const T& lo, const T& hi)
{
    return (v < lo) ? lo : (hi < v) ? hi : v;
}

/**
 * @brief Clamps a value between a minimum and maximum using a custom comparator
 * @tparam T Value type
 * @tparam Compare Comparator type with signature bool(const T&, const T&)
 * @param v Value to clamp
 * @param lo Lower bound
 * @param hi Upper bound
 * @param comp Comparator function (returns true if first arg is less than second)
 * @return lo if v < lo, hi if v > hi, otherwise v
 */
template<typename T, typename Compare>
constexpr const T& clamp(const T& v, const T& lo, const T& hi, Compare comp)
{
    return comp(v, lo) ? lo : comp(hi, v) ? hi : v;
}

//=============================================================================
// copy - Copies elements from one range to another
//=============================================================================

/**
 * @brief Copies elements from the range [first, last) to another range
 * @tparam InputIt Input iterator type
 * @tparam OutputIt Output iterator type
 * @param first Beginning of the source range
 * @param last End of the source range
 * @param d_first Beginning of the destination range
 * @return Iterator to the element past the last copied element in destination
 * @note Destination range must not overlap with source range such that d_first
 *       is in [first, last). For overlapping ranges where d_first > first,
 *       use copy_backward instead.
 */
template<typename InputIt, typename OutputIt>
constexpr OutputIt copy(InputIt first, InputIt last, OutputIt d_first)
{
    while (first != last) {
        *d_first = *first;
        ++d_first;
        ++first;
    }
    return d_first;
}

//=============================================================================
// copy_n - Copies a specific number of elements
//=============================================================================

/**
 * @brief Copies exactly count elements starting from first to d_first
 * @tparam InputIt Input iterator type
 * @tparam Size Integer type representing the count
 * @tparam OutputIt Output iterator type
 * @param first Beginning of the source range
 * @param count Number of elements to copy
 * @param d_first Beginning of the destination range
 * @return Iterator to the element past the last copied element in destination
 * @note If count <= 0, no elements are copied and d_first is returned
 */
template<typename InputIt, typename Size, typename OutputIt>
constexpr OutputIt copy_n(InputIt first, Size count, OutputIt d_first)
{
    if (count > 0) {
        for (Size i = 0; i < count; ++i) {
            *d_first = *first;
            ++d_first;
            ++first;
        }
    }
    return d_first;
}

//=============================================================================
// copy_backward - Copies elements in reverse order
//=============================================================================

/**
 * @brief Copies elements from [first, last) to a range ending at d_last
 * @tparam BidirIt1 Bidirectional iterator type for source
 * @tparam BidirIt2 Bidirectional iterator type for destination
 * @param first Beginning of the source range
 * @param last End of the source range
 * @param d_last End of the destination range
 * @return Iterator to the first copied element in destination
 * @note Elements are copied in reverse order (last element first), but their
 *       relative order is preserved. Use this when source and destination
 *       ranges overlap and d_last > last.
 */
template<typename BidirIt1, typename BidirIt2>
constexpr BidirIt2 copy_backward(BidirIt1 first, BidirIt1 last, BidirIt2 d_last)
{
    while (first != last) {
        --last;
        --d_last;
        *d_last = *last;
    }
    return d_last;
}

//=============================================================================
// copy_if - Copies elements satisfying a predicate
//=============================================================================

/**
 * @brief Copies elements for which predicate returns true
 * @tparam InputIt Input iterator type
 * @tparam OutputIt Output iterator type
 * @tparam UnaryPredicate Predicate type with signature bool(const T&)
 * @param first Beginning of the source range
 * @param last End of the source range
 * @param d_first Beginning of the destination range
 * @param pred Unary predicate that returns true for elements to copy
 * @return Iterator to the element past the last copied element in destination
 */
template<typename InputIt, typename OutputIt, typename UnaryPredicate>
constexpr OutputIt copy_if(InputIt first, InputIt last, OutputIt d_first, UnaryPredicate pred)
{
    while (first != last) {
        if (pred(*first)) {
            *d_first = *first;
            ++d_first;
        }
        ++first;
    }
    return d_first;
}

//=============================================================================
// find - Finds the first element equal to a value
//=============================================================================

/**
 * @brief Finds the first element equal to the given value
 * @tparam InputIt Input iterator type
 * @tparam T Value type
 * @param first Beginning of the range to search
 * @param last End of the range to search
 * @param value Value to search for
 * @return Iterator to the first element equal to value, or last if not found
 */
template<typename InputIt, typename T>
constexpr InputIt find(InputIt first, InputIt last, const T& value)
{
    while (first != last) {
        if (*first == value) {
            return first;
        }
        ++first;
    }
    return last;
}

//=============================================================================
// find_if - Finds the first element satisfying a predicate
//=============================================================================

/**
 * @brief Finds the first element for which predicate returns true
 * @tparam InputIt Input iterator type
 * @tparam UnaryPredicate Predicate type with signature bool(const T&)
 * @param first Beginning of the range to search
 * @param last End of the range to search
 * @param pred Unary predicate that returns true for the desired element
 * @return Iterator to the first element satisfying pred, or last if not found
 */
template<typename InputIt, typename UnaryPredicate>
constexpr InputIt find_if(InputIt first, InputIt last, UnaryPredicate pred)
{
    while (first != last) {
        if (pred(*first)) {
            return first;
        }
        ++first;
    }
    return last;
}

} // namespace atl
