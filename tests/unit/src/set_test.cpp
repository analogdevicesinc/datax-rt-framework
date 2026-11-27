/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/set.hpp"

#include "core/atomic.hpp"
#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Basic Tests
// =============================================================================

TEST_CASE(set_insert_and_size)
{
    atl::Set<int> set;

    for (int i = 0; i < 10; i++) {
        set.insert(i);
    }

    ASSERT_EQ(set.size(), 10U);
}

TEST_CASE(set_insert_duplicates_rejected)
{
    atl::Set<int> set;

    auto result1 = set.insert(5);
    ASSERT_TRUE(result1.second);
    ASSERT_EQ(set.size(), 1U);

    auto result2 = set.insert(5);
    ASSERT_FALSE(result2.second);
    ASSERT_EQ(set.size(), 1U);

    ASSERT_EQ(result1.first, result2.first);
}

TEST_CASE(set_find)
{
    atl::Set<int> set;
    set.insert(5);
    set.insert(10);

    auto it = set.find(5);
    ASSERT_TRUE(it != set.end());
    ASSERT_EQ(*it, 5);

    it = set.find(999);
    ASSERT_TRUE(it == set.end());
}

TEST_CASE(set_contains)
{
    atl::Set<int> set;
    set.insert(1);
    set.insert(2);
    set.insert(3);

    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(2));
    ASSERT_TRUE(set.contains(3));
    ASSERT_FALSE(set.contains(4));
    ASSERT_FALSE(set.contains(0));
}

TEST_CASE(set_erase_by_value)
{
    atl::Set<int> set;
    set.insert(1);
    set.insert(2);
    set.insert(3);

    set.erase(2);
    ASSERT_EQ(set.size(), 2U);

    ASSERT_FALSE(set.contains(2));
    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(3));
}

TEST_CASE(set_erase_nonexistent)
{
    atl::Set<int> set;
    set.insert(1);

    set.erase(999);
    ASSERT_EQ(set.size(), 1U);
}

// =============================================================================
// Iterator Tests
// =============================================================================

TEST_CASE(set_iterator_sorted_order)
{
    atl::Set<int> set;
    set.insert(5);
    set.insert(1);
    set.insert(9);
    set.insert(3);
    set.insert(7);

    int expected[] = {1, 3, 5, 7, 9};
    int idx = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
}

TEST_CASE(set_erase_via_iterator)
{
    atl::Set<int> set;
    for (int i = 0; i < 5; i++) {
        set.insert(i);
    }

    for (auto it = set.begin(); it != set.end();) {
        it = set.erase(it);
    }

    ASSERT_EQ(set.size(), 0U);
}

// =============================================================================
// Copy and Move Tests
// =============================================================================

TEST_CASE(set_copy_constructor)
{
    atl::Set<int> set1;
    set1.insert(1);
    set1.insert(2);
    set1.insert(3);

    atl::Set<int> set2(set1);

    ASSERT_EQ(set2.size(), 3U);
    ASSERT_TRUE(set2.contains(1));
    ASSERT_TRUE(set2.contains(2));
    ASSERT_TRUE(set2.contains(3));
}

TEST_CASE(set_copy_assignment)
{
    atl::Set<int> set1;
    set1.insert(1);
    set1.insert(2);

    atl::Set<int> set2;
    set2.insert(99);

    set2 = set1;

    ASSERT_EQ(set2.size(), 2U);
    ASSERT_TRUE(set2.contains(1));
    ASSERT_TRUE(set2.contains(2));
    ASSERT_FALSE(set2.contains(99));
}

TEST_CASE(set_move_constructor)
{
    atl::Set<int> set1;
    set1.insert(1);
    set1.insert(2);

    atl::Set<int> set2(atl::move(set1));

    ASSERT_EQ(set2.size(), 2U);
    ASSERT_TRUE(set2.contains(1));
    ASSERT_TRUE(set2.contains(2));
    ASSERT_EQ(set1.size(), 0U);
}

TEST_CASE(set_move_assignment)
{
    atl::Set<int> set1;
    set1.insert(1);
    set1.insert(2);

    atl::Set<int> set2;
    set2.insert(99);

    set2 = atl::move(set1);

    ASSERT_EQ(set2.size(), 2U);
    ASSERT_TRUE(set2.contains(1));
    ASSERT_TRUE(set2.contains(2));
    ASSERT_EQ(set1.size(), 0U);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_CASE(set_clear)
{
    atl::Set<int> set;
    set.insert(1);
    set.insert(2);
    set.insert(3);

    set.clear();
    ASSERT_EQ(set.size(), 0U);
    ASSERT_TRUE(set.empty());
}

TEST_CASE(set_reserve)
{
    atl::Set<int> set;
    set.reserve(100);

    ASSERT_EQ(set.capacity(), 100U);
    ASSERT_EQ(set.size(), 0U);
}

TEST_CASE(set_erase_first_last_middle)
{
    atl::Set<int> set;
    for (int i = 0; i < 10; i++) {
        set.insert(i);
    }

    set.erase(0);
    ASSERT_EQ(set.size(), 9U);

    set.erase(9);
    ASSERT_EQ(set.size(), 8U);

    set.erase(5);
    ASSERT_EQ(set.size(), 7U);

    ASSERT_FALSE(set.contains(0));
    ASSERT_FALSE(set.contains(9));
    ASSERT_FALSE(set.contains(5));
    ASSERT_TRUE(set.contains(8));
}

TEST_CASE(set_erase_end_iterator)
{
    atl::Set<int> set;
    set.insert(1);

    auto result = set.erase(set.end());
    ASSERT_TRUE(result == set.end());
    ASSERT_EQ(set.size(), 1U);
}

TEST_CASE(set_emplace)
{
    atl::Set<int> set;

    auto result = set.emplace(42);
    ASSERT_TRUE(result.second);
    ASSERT_EQ(*result.first, 42);

    auto result2 = set.emplace(42);
    ASSERT_FALSE(result2.second);
}

TEST_CASE(set_pop_back)
{
    atl::Set<int> set;
    set.insert(1);
    set.insert(5);
    set.insert(3);

    set.pop_back();
    ASSERT_EQ(set.size(), 2U);
    ASSERT_FALSE(set.contains(5));
}

TEST_CASE(set_empty_operations)
{
    atl::Set<int> set;

    // find on empty set should return end
    auto it = set.find(42);
    ASSERT_TRUE(it == set.end());

    // erase on empty set should not crash
    set.erase(42);
    ASSERT_EQ(set.size(), 0U);

    // contains on empty set should return false
    ASSERT_FALSE(set.contains(42));
}

TEST_CASE(set_single_element)
{
    atl::Set<int> set;

    // Insert single element
    auto result = set.insert(42);
    ASSERT_TRUE(result.second);
    ASSERT_EQ(set.size(), 1U);

    // Find it
    ASSERT_TRUE(set.contains(42));
    auto it = set.find(42);
    ASSERT_EQ(*it, 42);

    // Iterate over it
    int count = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, 42);
        count++;
    }
    ASSERT_EQ(count, 1);

    // Erase it
    set.erase(42);
    ASSERT_EQ(set.size(), 0U);
    ASSERT_TRUE(set.empty());
}

TEST_CASE(set_binary_search_large)
{
    atl::Set<int> set;

    // Insert 100 elements in reverse order
    for (int i = 99; i >= 0; --i) {
        set.insert(i);
    }

    ASSERT_EQ(set.size(), 100U);

    // Verify all elements are found
    for (int i = 0; i < 100; ++i) {
        ASSERT_TRUE(set.contains(i));
    }

    // Verify sorted order
    int prev = -1;
    for (int& it : set) {
        ASSERT_TRUE(it > prev);
        prev = it;
    }
}

TEST_CASE(set_array_constructor)
{
    int arr[] = {5, 3, 8, 1, 3, 5}; // includes duplicates
    atl::Set<int> set(arr);

    // Should have 4 unique elements
    ASSERT_EQ(set.size(), 4U);
    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(3));
    ASSERT_TRUE(set.contains(5));
    ASSERT_TRUE(set.contains(8));

    // Verify sorted order
    int expected[] = {1, 3, 5, 8};
    int idx = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
}

TEST_CASE(set_iterator_constructor)
{
    int arr[] = {7, 2, 9, 2, 4}; // includes duplicate
    atl::Set<int> set(arr, arr + 5);

    ASSERT_EQ(set.size(), 4U);
    ASSERT_TRUE(set.contains(2));
    ASSERT_TRUE(set.contains(4));
    ASSERT_TRUE(set.contains(7));
    ASSERT_TRUE(set.contains(9));
}

TEST_CASE(set_pointer_values)
{
    int a = 1, b = 2, c = 3;
    atl::Set<int*> set;

    set.insert(&a);
    set.insert(&b);
    set.insert(&c);
    set.insert(&a); // duplicate

    ASSERT_EQ(set.size(), 3U);
    ASSERT_TRUE(set.contains(&a));
    ASSERT_TRUE(set.contains(&b));
    ASSERT_TRUE(set.contains(&c));

    set.erase(&b);
    ASSERT_EQ(set.size(), 2U);
    ASSERT_FALSE(set.contains(&b));
}

TEST_CASE(set_self_assignment)
{
    atl::Set<int> set;
    set.insert(1);
    set.insert(2);
    set.insert(3);

    // Copy self-assignment
    auto& self = set;
    set = self;
    ASSERT_EQ(set.size(), 3U);
    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(2));
    ASSERT_TRUE(set.contains(3));

    // Move self-assignment
    set = atl::move(set);
    ASSERT_EQ(set.size(), 3U);
    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(2));
    ASSERT_TRUE(set.contains(3));
}

TEST_CASE(set_insert_ascending_order)
{
    atl::Set<int> set;

    // Insert in ascending order (all inserts at end)
    for (int i = 0; i < 50; ++i) {
        auto result = set.insert(i);
        ASSERT_TRUE(result.second);
    }

    ASSERT_EQ(set.size(), 50U);

    // Verify all elements present and sorted
    int idx = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, idx);
        idx++;
    }
}

TEST_CASE(set_const_iterator)
{
    atl::Set<int> set;
    set.insert(3);
    set.insert(1);
    set.insert(2);

    const atl::Set<int>& const_set = set;

    // Test cbegin/cend
    int expected[] = {1, 2, 3};
    int idx = 0;
    for (const auto& val : const_set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
    ASSERT_EQ(idx, 3);

    // Test const begin/end
    idx = 0;
    for (const auto& val : const_set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
}

TEST_CASE(set_pop_back_empty)
{
    atl::Set<int> set;

    // pop_back on empty set should not crash
    set.pop_back();
    ASSERT_EQ(set.size(), 0U);
    ASSERT_TRUE(set.empty());
}

TEST_CASE(set_initializer_list_constructor)
{
    atl::Set<int> set = {5, 3, 8, 1, 3, 5}; // includes duplicates

    ASSERT_EQ(set.size(), 4U);
    ASSERT_TRUE(set.contains(1));
    ASSERT_TRUE(set.contains(3));
    ASSERT_TRUE(set.contains(5));
    ASSERT_TRUE(set.contains(8));

    // Verify sorted order
    int expected[] = {1, 3, 5, 8};
    int idx = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
}

TEST_CASE(set_initializer_list_assignment)
{
    atl::Set<int> set;
    set.insert(99);

    set = {10, 20, 30};

    ASSERT_EQ(set.size(), 3U);
    ASSERT_TRUE(set.contains(10));
    ASSERT_TRUE(set.contains(20));
    ASSERT_TRUE(set.contains(30));
    ASSERT_FALSE(set.contains(99));
}

TEST_CASE(set_pointer_reference_stability)
{
    atl::Set<int> set;

    // Insert the element whose address we will track.
    const int tracked = 500;
    set.insert(tracked);

    // Capture a pointer to the stored value.
    const int* p = &*set.find(tracked);

    // Insert enough sibling values to force multiple growths (from capacity 4).
    for (int i = 0; i < 200; i++) {
        if (i != tracked) {
            set.insert(i);
        }
    }

    // Erase a batch of siblings to trigger pointer-array shifts.
    for (int i = 0; i < 100; i++) {
        if (i != tracked) {
            set.erase(i);
        }
    }

    // The address must be unchanged after all that relocation, and still
    // refers to the same value.
    ASSERT_EQ(&*set.find(tracked), p);
    ASSERT_EQ(*p, tracked);
}

TEST_CASE(set_reserve_preserves_data)
{
    atl::Set<int> set;
    set.insert(5);
    set.insert(10);
    set.insert(15);

    // Reserve more capacity
    set.reserve(100);

    // Data should be preserved
    ASSERT_EQ(set.capacity(), 100U);
    ASSERT_EQ(set.size(), 3U);
    ASSERT_TRUE(set.contains(5));
    ASSERT_TRUE(set.contains(10));
    ASSERT_TRUE(set.contains(15));

    // Verify sorted order is maintained
    int expected[] = {5, 10, 15};
    int idx = 0;
    for (const auto& val : set) {
        ASSERT_EQ(val, expected[idx]);
        idx++;
    }
}

// =============================================================================
// Emplace Non-Movable Type Tests
// =============================================================================

namespace {

struct NonMovable
{
    int value;

    explicit NonMovable(int v) : value(v) {}

    NonMovable(const NonMovable&) = delete;
    NonMovable(NonMovable&&) = delete;
    NonMovable& operator=(const NonMovable&) = delete;
    NonMovable& operator=(NonMovable&&) = delete;

    bool operator<(const NonMovable& other) const { return value < other.value; }
};

} // namespace

TEST_CASE(set_emplace_non_movable)
{
    atl::Set<NonMovable> set;

    auto [it, inserted] = set.emplace(42);
    ASSERT_TRUE(inserted);
    ASSERT_EQ(it->value, 42);
    ASSERT_EQ(set.size(), 1U);

    auto [it2, inserted2] = set.emplace(42);
    ASSERT_FALSE(inserted2);
    ASSERT_EQ(it2->value, 42);
    ASSERT_EQ(set.size(), 1U);
}

TEST_CASE(set_emplace_non_movable_sorted)
{
    atl::Set<NonMovable> set;

    set.emplace(5);
    set.emplace(1);
    set.emplace(9);
    set.emplace(3);

    ASSERT_EQ(set.size(), 4U);

    int expected[] = {1, 3, 5, 9};
    int idx = 0;
    for (auto it = set.begin(); it != set.end(); ++it) {
        ASSERT_EQ(it->value, expected[idx]);
        idx++;
    }
}

TEST_CASE(set_emplace_non_movable_pointer_stability)
{
    atl::Set<NonMovable> set;

    set.emplace(100);
    const NonMovable* ptr = &*set.find(NonMovable{100});

    for (int i = 0; i < 50; i++) {
        if (i != 100) {
            set.emplace(i);
        }
    }

    ASSERT_EQ(&*set.find(NonMovable{100}), ptr);
    ASSERT_EQ(ptr->value, 100);
}
