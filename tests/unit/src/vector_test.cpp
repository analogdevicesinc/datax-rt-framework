/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/vector.hpp"

#include <stdio.h>

#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Basic Tests
// =============================================================================

// NOLINTBEGIN

TEST_CASE(vector_push_back_and_size)
{
    atl::Vector<int> vec;

    for (int i = 0; i < 10; i++) {
        vec.push_back(i);
    }

    ASSERT_EQ(vec.size(), 10U);
}

TEST_CASE(vector_pop_back)
{
    atl::Vector<int> vec;

    for (int i = 0; i < 5; i++) {
        vec.push_back(i);
    }

    vec.pop_back();
    ASSERT_EQ(vec.size(), 4U);
    ASSERT_EQ(vec[3], 3);
}

TEST_CASE(vector_index_access)
{
    atl::Vector<int> vec;
    vec.push_back(10);
    vec.push_back(20);
    vec.push_back(30);

    ASSERT_EQ(vec[0], 10);
    ASSERT_EQ(vec[1], 20);
    ASSERT_EQ(vec[2], 30);
}

TEST_CASE(vector_at_valid_index)
{
    atl::Vector<int> vec;
    vec.push_back(10);
    vec.push_back(20);
    vec.push_back(30);

    ASSERT_EQ(vec.at(0), atl::Some(10));
    ASSERT_EQ(vec.at(1), atl::Some(20));
    ASSERT_EQ(vec.at(2), atl::Some(30));
}

TEST_CASE(vector_at_out_of_bounds)
{
    atl::Vector<int> vec;
    vec.push_back(10);
    vec.push_back(20);

    ASSERT_EQ(vec.at(2), atl::None);
    ASSERT_EQ(vec.at(100), atl::None);
}

TEST_CASE(vector_at_empty)
{
    atl::Vector<int> vec;
    ASSERT_EQ(vec.at(0), atl::None);
}

TEST_CASE(vector_at_modify_through_reference)
{
    atl::Vector<int> vec;
    vec.push_back(10);
    vec.push_back(20);

    vec.at(0).get_unsafe() = 100;
    ASSERT_EQ(vec[0], 100);
}

TEST_CASE(vector_empty_and_clear)
{
    atl::Vector<int> vec;
    ASSERT_TRUE(vec.empty());

    vec.push_back(42);
    ASSERT_FALSE(vec.empty());

    vec.clear();
    ASSERT_TRUE(vec.empty());
    ASSERT_EQ(vec.size(), 0U);
}

// =============================================================================
// Iterator Tests
// =============================================================================

TEST_CASE(vector_iterators)
{
    atl::Vector<int> vec;
    for (int i = 0; i < 5; i++) {
        vec.push_back(i * 10);
    }

    int expected = 0;
    for (auto it = vec.begin(); it != vec.end(); ++it) {
        ASSERT_EQ(*it, expected);
        expected += 10;
    }
}

TEST_CASE(vector_erase_iterator)
{
    atl::Vector<int> vec;
    for (int i = 0; i < 5; i++) {
        vec.push_back(i);
    }

    // Erase element at index 2 (value 2)
    auto it = vec.begin();
    ++it;
    ++it;
    vec.erase(it);

    ASSERT_EQ(vec.size(), 4U);
    ASSERT_EQ(vec[0], 0);
    ASSERT_EQ(vec[1], 1);
    ASSERT_EQ(vec[2], 3);
    ASSERT_EQ(vec[3], 4);
}

TEST_CASE(vector_erase_all_elements)
{
    atl::Vector<int> vec;
    for (int i = 0; i < 3; i++) {
        vec.push_back(i);
    }

    for (auto it = vec.begin(); it != vec.end();) {
        it = vec.erase(it);
    }

    ASSERT_TRUE(vec.empty());
}

// =============================================================================
// Front/Back Tests
// =============================================================================

TEST_CASE(vector_front_back)
{
    atl::Vector<int> vec;
    vec.push_back(100);
    vec.push_back(200);
    vec.push_back(300);

    ASSERT_EQ(vec.front(), atl::Some(100));
    ASSERT_EQ(vec.back(), atl::Some(300));

    atl::Vector<int> empty_vec;
    ASSERT_EQ(empty_vec.front(), atl::None);
    ASSERT_EQ(empty_vec.back(), atl::None);
}

// =============================================================================
// Pointer Element Tests
// =============================================================================

TEST_CASE(vector_pointer_elements)
{
    class MyClass
    {
    public:
        MyClass() = default;
        ~MyClass() = default;

        void put(int value) { m_value = value; }

        int get() { return m_value; }
    private:
        int m_value;
    };

    atl::Vector<MyClass*> vec;
    MyClass* obj = nullptr;

    for (int i = 0; i < 10; i++) {
        obj = new MyClass;
        obj->put(i);
        vec.push_back(obj);
    }

    ASSERT_EQ(vec.size(), 10U);

    for (size_t i = 10; i > 0; i--) {
        obj = vec[i - 1];
        ASSERT_EQ(obj->get(), static_cast<int>(i - 1));
        vec.pop_back();
        delete obj;
    }

    ASSERT_EQ(vec.size(), 0U);
}

// =============================================================================
// Reserve/Capacity Tests
// =============================================================================

TEST_CASE(vector_reserve)
{
    atl::Vector<int> vec;
    vec.reserve(100);

    ASSERT_GE(vec.capacity(), 100U);
    ASSERT_EQ(vec.size(), 0U);

    for (int i = 0; i < 50; i++) {
        vec.push_back(i);
    }

    ASSERT_EQ(vec.size(), 50U);
    ASSERT_GE(vec.capacity(), 100U);
}

// =============================================================================
// Constructor Tests (with lifecycle validation)
// =============================================================================

TEST_CASE(vector_count_constructor)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec(5);
        ASSERT_EQ(vec.size(), 5U);
        ASSERT_EQ(construction_count(), 5);
        ASSERT_EQ(copy_count(), 0);
        for (size_t i = 0; i < 5; ++i) {
            ASSERT_EQ(vec[i].value, 0);
        }
    }
    ASSERT_EQ(destruction_count(), 5);
}

TEST_CASE(vector_count_value_constructor)
{
    reset_counters();
    {
        Tracked val(42);
        reset_counters(); // Reset after creating val
        atl::Vector<Tracked> vec(3, val);
        ASSERT_EQ(vec.size(), 3U);
        ASSERT_EQ(copy_count(), 3);
        for (size_t i = 0; i < 3; ++i) {
            ASSERT_EQ(vec[i].value, 42);
        }
    }
    // 3 elements destroyed + val destroyed
    ASSERT_EQ(destruction_count(), 4);
}

TEST_CASE(vector_initializer_list_assignment)
{
    atl::Vector<int> vec;
    vec.push_back(99);

    vec = {10, 20, 30};

    ASSERT_EQ(vec.size(), 3U);
    ASSERT_EQ(vec[0], 10);
    ASSERT_EQ(vec[1], 20);
    ASSERT_EQ(vec[2], 30);
}

TEST_CASE(vector_range_constructor)
{
    int arr[] = {10, 20, 30, 40, 50};
    atl::Vector<int> vec(arr, arr + 5);

    ASSERT_EQ(vec.size(), 5U);
    for (int i = 0; i < 5; ++i) {
        ASSERT_EQ(vec[static_cast<size_t>(i)], (i + 1) * 10);
    }
}

TEST_CASE(vector_shrink_to_fit)
{
    atl::Vector<int> vec;
    vec.push_back(1);
    vec.push_back(2);
    vec.push_back(3);
    vec.reserve(100);

    ASSERT_GE(vec.capacity(), 100U);

    vec.shrink_to_fit();

    ASSERT_EQ(vec.capacity(), 3U);
    ASSERT_EQ(vec.size(), 3U);
    ASSERT_EQ(vec[0], 1);
    ASSERT_EQ(vec[1], 2);
    ASSERT_EQ(vec[2], 3);

    vec.clear();
    ASSERT_EQ(vec.size(), 0U);
    ASSERT_EQ(vec.capacity(), 3U);
    vec.shrink_to_fit();
    ASSERT_EQ(vec.capacity(), 0U);

    // Shrink empty vector
    atl::Vector<int> empty;
    empty.reserve(50);
    empty.shrink_to_fit();
    ASSERT_EQ(empty.capacity(), 0U);
    ASSERT_EQ(empty.size(), 0U);
}

TEST_CASE(vector_initializer_list_constructor)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec({Tracked(1), Tracked(2), Tracked(3)});
        ASSERT_EQ(vec.size(), 3U);
        ASSERT_EQ(vec[0].value, 1);
        ASSERT_EQ(vec[1].value, 2);
        ASSERT_EQ(vec[2].value, 3);
    }
}

// =============================================================================
// Copy/Move Semantics Tests
// =============================================================================

TEST_CASE(vector_copy_constructor)
{
    reset_counters();
    {
        atl::Vector<Tracked> original;
        original.push_back(Tracked(10));
        original.push_back(Tracked(20));
        reset_counters();

        atl::Vector<Tracked> copy(original);

        ASSERT_EQ(copy.size(), 2U);
        ASSERT_EQ(copy_count(), 2);
        ASSERT_EQ(copy[0].value, 10);
        ASSERT_EQ(copy[1].value, 20);

        // Verify independence
        copy[0].value = 100;
        ASSERT_EQ(original[0].value, 10);
    }
    // 2 in original + 2 in copy
    ASSERT_EQ(destruction_count(), 4);
}

TEST_CASE(vector_move_constructor)
{
    reset_counters();
    {
        atl::Vector<Tracked> original;
        original.push_back(Tracked(10));
        original.push_back(Tracked(20));
        auto* original_data = original.data();
        reset_counters();

        atl::Vector<Tracked> moved(atl::move(original));

        // No element moves - just pointer transfer
        ASSERT_EQ(move_count(), 0);
        ASSERT_EQ(moved.size(), 2U);
        ASSERT_EQ(moved.data(), original_data);
        ASSERT_EQ(original.size(), 0U);
        ASSERT_EQ(original.data(), nullptr);
        ASSERT_EQ(moved[0].value, 10);
        ASSERT_EQ(moved[1].value, 20);
    }
    // Only moved vector's 2 elements destroyed
    ASSERT_EQ(destruction_count(), 2);
}

TEST_CASE(vector_copy_assignment)
{
    reset_counters();
    {
        atl::Vector<Tracked> original;
        original.push_back(Tracked(10));
        original.push_back(Tracked(20));

        atl::Vector<Tracked> dest;
        dest.push_back(Tracked(99));
        reset_counters();

        dest = original;

        ASSERT_EQ(dest.size(), 2U);
        ASSERT_EQ(destruction_count(), 1); // Old element destroyed
        ASSERT_EQ(copy_count(), 2);
        ASSERT_EQ(dest[0].value, 10);
        ASSERT_EQ(dest[1].value, 20);

        // Self-assignment safety. Assign through a reference alias so clang's
        // -Wself-assign-overloaded does not reject the intentional self-copy
        // (it matches only a syntactically identical operand).
        reset_counters();
        atl::Vector<Tracked>& dest_alias = dest;
        dest = dest_alias;
        ASSERT_EQ(destruction_count(), 0);
        ASSERT_EQ(copy_count(), 0);
        ASSERT_EQ(dest.size(), 2U);
    }
}

TEST_CASE(vector_move_assignment)
{
    reset_counters();
    {
        atl::Vector<Tracked> original;
        original.push_back(Tracked(10));
        original.push_back(Tracked(20));

        atl::Vector<Tracked> dest;
        dest.push_back(Tracked(99));
        auto* original_data = original.data();
        reset_counters();

        dest = atl::move(original);

        // Old dest destroyed, no element moves
        ASSERT_EQ(destruction_count(), 1);
        ASSERT_EQ(move_count(), 0);
        ASSERT_EQ(dest.size(), 2U);
        ASSERT_EQ(dest.data(), original_data);
        ASSERT_EQ(original.size(), 0U);
        ASSERT_EQ(original.data(), nullptr);

        // Self-assignment safety
        reset_counters();
        dest = atl::move(dest);
        ASSERT_EQ(destruction_count(), 0);
        ASSERT_EQ(dest.size(), 2U);
    }
}

// =============================================================================
// emplace_back Tests
// =============================================================================

TEST_CASE(vector_emplace_back)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);

        reset_counters();
        Tracked& ref = vec.emplace_back(42);

        ASSERT_EQ(vec.size(), 1U);
        ASSERT_EQ(construction_count(), 1); // Direct construction
        ASSERT_EQ(copy_count(), 0);
        ASSERT_EQ(move_count(), 0);
        ASSERT_EQ(vec[0].value, 42);
        ASSERT_EQ(&ref, &vec[0]);
    }
}

TEST_CASE(vector_emplace_back_grows)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.emplace_back(1);
        vec.emplace_back(2);
        reset_counters();

        // This should trigger growth (capacity was 2)
        vec.emplace_back(3);

        ASSERT_EQ(vec.size(), 3U);
        // 2 move constructions for old elements + 1 construction for new = 3 total constructions
        // Note: construction_count() includes all constructors (default, copy, move)
        ASSERT_EQ(move_count(), 2);
        ASSERT_EQ(construction_count(), 3); // 2 moves + 1 direct
        // Old elements destroyed after move
        ASSERT_EQ(destruction_count(), 2);
    }
}

// =============================================================================
// resize Tests
// =============================================================================

TEST_CASE(vector_resize_grow)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        reset_counters();

        vec.resize(4);

        ASSERT_EQ(vec.size(), 4U);
        ASSERT_EQ(construction_count(), 3); // 3 new default-constructed elements
        ASSERT_EQ(vec[0].value, 1);
        ASSERT_EQ(vec[1].value, 0);
        ASSERT_EQ(vec[2].value, 0);
        ASSERT_EQ(vec[3].value, 0);
    }
}

TEST_CASE(vector_resize_shrink)
{
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.emplace_back(3);
        vec.emplace_back(4);
        reset_counters();

        vec.resize(2);

        ASSERT_EQ(vec.size(), 2U);
        ASSERT_EQ(destruction_count(), 2); // 2 elements destroyed
        ASSERT_EQ(vec[0].value, 1);
        ASSERT_EQ(vec[1].value, 2);
    }
}

TEST_CASE(vector_resize_with_value)
{
    reset_counters();
    {
        Tracked fill_val(99);
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        reset_counters();

        vec.resize(4, fill_val);

        ASSERT_EQ(vec.size(), 4U);
        ASSERT_EQ(copy_count(), 3); // 3 copies of fill_val
        ASSERT_EQ(vec[0].value, 1);
        ASSERT_EQ(vec[1].value, 99);
        ASSERT_EQ(vec[2].value, 99);
        ASSERT_EQ(vec[3].value, 99);
    }
}

// =============================================================================
// Search Operations Tests
// =============================================================================

TEST_CASE(vector_find)
{
    atl::Vector<int> vec;
    vec.push_back(10);
    vec.push_back(20);
    vec.push_back(30);
    vec.push_back(20);

    // Found
    auto it = vec.find(20);
    ASSERT_TRUE(it != vec.end());
    ASSERT_EQ(*it, 20);
    // Should return first occurrence
    ASSERT_EQ(it - vec.begin(), 1);

    // Not found
    auto it2 = vec.find(99);
    ASSERT_TRUE(it2 == vec.end());
}

TEST_CASE(vector_find_if)
{
    atl::Vector<int> vec;
    vec.push_back(1);
    vec.push_back(4);
    vec.push_back(6);
    vec.push_back(9);

    // Find first even number
    auto it = vec.find_if([](int x) { return x % 2 == 0; });
    ASSERT_TRUE(it != vec.end());
    ASSERT_EQ(*it, 4);

    // Not found
    auto it2 = vec.find_if([](int x) { return x > 100; });
    ASSERT_TRUE(it2 == vec.end());
}

TEST_CASE(vector_contains)
{
    atl::Vector<int> vec;
    ASSERT_FALSE(vec.contains(10)); // Empty case

    vec.push_back(10);
    vec.push_back(20);

    ASSERT_TRUE(vec.contains(10));
    ASSERT_TRUE(vec.contains(20));
    ASSERT_FALSE(vec.contains(30));
}

// =============================================================================
// retain Tests
// =============================================================================

TEST_CASE(vector_retain)
{
    // Keep all
    {
        atl::Vector<int> vec;
        vec.push_back(1);
        vec.push_back(2);
        vec.push_back(3);
        vec.retain([](int) { return true; });
        ASSERT_EQ(vec.size(), 3U);
    }

    // Keep none
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.emplace_back(3);
        reset_counters();

        vec.retain([](const Tracked&) { return false; });

        ASSERT_EQ(vec.size(), 0U);
        ASSERT_EQ(destruction_count(), 3);
    }

    // Keep some (even values)
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.emplace_back(3);
        vec.emplace_back(4);
        reset_counters();

        vec.retain([](const Tracked& t) { return t.value % 2 == 0; });

        ASSERT_EQ(vec.size(), 2U);
        ASSERT_EQ(vec[0].value, 2);
        ASSERT_EQ(vec[1].value, 4);
        ASSERT_EQ(destruction_count(), 2); // 1 and 3 destroyed
    }
}

// =============================================================================
// Lifecycle Invariants Test
// =============================================================================

TEST_CASE(vector_lifecycle_invariants)
{
    // Push/pop cycles
    // Note: construction_count() already includes all constructors (default, copy, move)
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.push_back(Tracked(1));
        vec.push_back(Tracked(2));
        vec.push_back(Tracked(3));
        vec.pop_back();
        vec.pop_back();
        vec.push_back(Tracked(4));
    }
    ASSERT_EQ(construction_count(), destruction_count());

    // Clear
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.clear();
        vec.emplace_back(3);
    }
    ASSERT_EQ(construction_count(), destruction_count());

    // Erase
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(10);
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.emplace_back(3);
        vec.erase(1U);
    }
    ASSERT_EQ(construction_count(), destruction_count());

    // Reserve with existing elements (move + destroy old)
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.emplace_back(1);
        vec.emplace_back(2);
        vec.reserve(100);
    }
    ASSERT_EQ(construction_count(), destruction_count());

    // Reserve on empty should not construct anything
    reset_counters();
    {
        atl::Vector<Tracked> vec;
        vec.reserve(100);
        ASSERT_EQ(construction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 0);
}

// =============================================================================
// Capacity invariant: capacity() must never exceed what data() can address
// =============================================================================

TEST_CASE(vector_copy_ctor_capacity_matches_storage)
{
    atl::Vector<int> src;
    src.reserve(10); // capacity 10, size 0

    ASSERT_NOT_NULL(src.data());
    ASSERT_EQ(src.capacity(), 10U);
    ASSERT_EQ(src.size(), 0U);

    atl::Vector<int> copy(src);

    ASSERT_EQ(copy.size(), src.size());
    ASSERT_EQ(copy.capacity(), copy.size());
}

TEST_CASE(vector_copy_assign_capacity_matches_storage)
{
    atl::Vector<int> src;
    src.reserve(10); // capacity 10, size 0

    ASSERT_NOT_NULL(src.data());
    ASSERT_EQ(src.capacity(), 10U);
    ASSERT_EQ(src.size(), 0U);

    atl::Vector<int> dst;
    dst = src;

    ASSERT_EQ(dst.size(), src.size());
    ASSERT_EQ(dst.capacity(), dst.size());
}

TEST_CASE(vector_copy_ctor_keeps_elements_and_fits_capacity)
{
    atl::Vector<int> src;
    src.reserve(10); // capacity 10, size 0
    src.push_back(1);
    src.push_back(2);
    src.push_back(3);

    atl::Vector<int> copy(src);

    ASSERT_EQ(copy.size(), 3U);
    ASSERT_EQ(copy.capacity(), copy.size());
    ASSERT_NOT_NULL(copy.data());
    ASSERT_EQ(copy[0], 1);
    ASSERT_EQ(copy[1], 2);
    ASSERT_EQ(copy[2], 3);
}

// NOLINTEND
