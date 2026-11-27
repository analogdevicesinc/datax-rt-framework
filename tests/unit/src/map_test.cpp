/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/map.hpp"

#include <stdio.h>

#include "core/atomic.hpp"
#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Basic Tests
// =============================================================================

TEST_CASE(map_insert_and_size)
{
    atl::Map<int, int> map;

    for (int i = 0; i < 10; i++) {
        map.insert(i, i * 10);
    }

    ASSERT_EQ(map.size(), 10U);
}

TEST_CASE(map_index_access)
{
    atl::Map<int, int> map;
    map.insert(1, 100);
    map.insert(2, 200);
    map.insert(3, 300);

    ASSERT_EQ(map[1], 100);
    ASSERT_EQ(map[2], 200);
    ASSERT_EQ(map[3], 300);
}

TEST_CASE(map_find)
{
    atl::Map<int, int> map;
    map.insert(5, 50);
    map.insert(10, 100);

    auto it = map.find(5);
    ASSERT_NE(it, map.end());
    ASSERT_EQ(it->second, 50);

    it = map.find(999);
    ASSERT_EQ(it, map.end());
}

TEST_CASE(map_erase_by_key)
{
    atl::Map<int, int> map;
    map.insert(1, 10);
    map.insert(2, 20);
    map.insert(3, 30);

    map.erase(2);
    ASSERT_EQ(map.size(), 2U);

    // Verify key 2 is gone
    auto it = map.find(2);
    ASSERT_EQ(it, map.end());
}

TEST_CASE(map_erase_nonexistent_key)
{
    atl::Map<int, int> map;
    map.insert(1, 10);

    map.erase(999);
    ASSERT_EQ(map.size(), 1U);
}

TEST_CASE(map_access_missing_key_returns_default)
{
    atl::Map<int, int*> map;
    int* ptr = map[999];
    ASSERT_NULL(ptr);
}

// =============================================================================
// Iterator Tests
// =============================================================================

TEST_CASE(map_iterator_traversal)
{
    atl::Map<int, int> map;
    for (int i = 0; i < 5; i++) {
        map.insert(i, i * 10);
    }

    int count = 0;
    for (auto it = map.begin(); it != map.end(); ++it) {
        ASSERT_EQ(it->first, count);
        ASSERT_EQ(it->second, count * 10);
        count++;
    }
    ASSERT_EQ(count, 5);
}

TEST_CASE(map_erase_via_iterator)
{
    atl::Map<int, int> map;
    for (int i = 0; i < 5; i++) {
        map.insert(i, i);
    }

    for (auto it = map.begin(); it != map.end();) {
        it = map.erase(it);
    }

    ASSERT_EQ(map.size(), 0U);
}

// =============================================================================
// Pointer Value Tests
// =============================================================================

TEST_CASE(map_pointer_values)
{
    class MyClass
    {
    public:
        MyClass() = default;
        ~MyClass() = default;

        void put(int value) { m_value = value; }

        [[nodiscard]] int get() const { return m_value; }
    private:
        int m_value;
    };

    atl::Map<int, MyClass*> map;
    MyClass* obj = nullptr;

    for (int i = 0; i < 10; i++) {
        obj = new MyClass;
        obj->put(i);
        map.insert(i, obj);
    }

    ASSERT_EQ(map.size(), 10U);

    for (int i = static_cast<int>(map.size()) - 1; i >= 0; i--) {
        auto it = map.find(i);
        ASSERT_NE(it, map.end());
        obj = map[i];
        ASSERT_EQ(obj->get(), i);
        map.pop_back();
        delete obj;
    }

    ASSERT_EQ(map.size(), 0U);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_CASE(map_erase_first_last_middle)
{
    atl::Map<int, int*> map;
    int values[10];
    for (int i = 0; i < 10; i++) {
        values[i] = i;
        map.insert(i, &values[i]);
    }

    map.erase(0);
    ASSERT_EQ(map.size(), 9U);

    map.erase(9);
    ASSERT_EQ(map.size(), 8U);

    map.erase(5);
    ASSERT_EQ(map.size(), 7U);

    ASSERT_NULL(map[0]);
    ASSERT_NULL(map[9]);
    ASSERT_NULL(map[5]);
    ASSERT_NOT_NULL(map[8]);
}

TEST_CASE(map_erase_end_iterator)
{
    atl::Map<int, int> map;
    map.insert(1, 10);

    auto it = map.end();
    map.erase(it);

    ASSERT_EQ(map.size(), 1U);
}

// =============================================================================
// Sorted Order Tests (New)
// =============================================================================

TEST_CASE(map_sorted_order)
{
    atl::Map<int, int> map;

    // Insert in random order
    map.insert(5, 50);
    map.insert(1, 10);
    map.insert(9, 90);
    map.insert(3, 30);
    map.insert(7, 70);

    // Verify iteration is in sorted key order
    int expected_keys[] = {1, 3, 5, 7, 9};
    int idx = 0;
    for (auto it = map.begin(); it != map.end(); ++it) {
        ASSERT_EQ(it->first, expected_keys[idx]);
        ASSERT_EQ(it->second, expected_keys[idx] * 10);
        idx++;
    }
    ASSERT_EQ(idx, 5);
}

TEST_CASE(map_binary_search_large)
{
    atl::Map<int, int> map;

    // Insert 100 elements in reverse order
    for (int i = 99; i >= 0; i--) {
        map.insert(i, i * 10);
    }

    ASSERT_EQ(map.size(), 100U);

    // Verify all elements can be found
    for (int i = 0; i < 100; i++) {
        auto it = map.find(i);
        ASSERT_TRUE(it != map.end());
        ASSERT_EQ(it->first, i);
        ASSERT_EQ(it->second, i * 10);
    }

    // Verify elements not in map return end()
    ASSERT_TRUE(map.find(100) == map.end());
    ASSERT_TRUE(map.find(-1) == map.end());
}

// =============================================================================
// Insert Return Value Tests (New)
// =============================================================================

TEST_CASE(map_insert_returns_pair)
{
    atl::Map<int, int> map;

    auto result = map.insert(5, 50);
    ASSERT_TRUE(result.second); // Was inserted
    ASSERT_EQ(result.first->first, 5);
    ASSERT_EQ(result.first->second, 50);
}

TEST_CASE(map_insert_duplicate_returns_false)
{
    atl::Map<int, int> map;

    map.insert(5, 50);
    auto result = map.insert(5, 999);

    ASSERT_FALSE(result.second); // Was NOT inserted (key exists)
    ASSERT_EQ(result.first->first, 5);
    ASSERT_EQ(result.first->second, 50); // Original value preserved
    ASSERT_EQ(map.size(), 1U);
}

TEST_CASE(map_insert_or_assign)
{
    atl::Map<int, int> map;

    // Initial insert
    auto it = map.insert_or_assign(5, 50);
    ASSERT_EQ(it->second, 50);
    ASSERT_EQ(map.size(), 1U);

    // Update existing
    it = map.insert_or_assign(5, 999);
    ASSERT_EQ(it->second, 999);
    ASSERT_EQ(map.size(), 1U);

    // Insert new
    it = map.insert_or_assign(10, 100);
    ASSERT_EQ(it->second, 100);
    ASSERT_EQ(map.size(), 2U);
}

// =============================================================================
// Constructor Tests
// =============================================================================

TEST_CASE(map_iterator_constructor)
{
    atl::Pair<int, int> pairs[] = {{5, 50}, {3, 30}, {7, 70}};

    atl::Map<int, int> map(&pairs[0], &pairs[3]);

    ASSERT_EQ(map.size(), 3U);
    ASSERT_EQ(map[3], 30);
    ASSERT_EQ(map[5], 50);
    ASSERT_EQ(map[7], 70);
}

// =============================================================================
// Move Semantics Tests (New)
// =============================================================================

TEST_CASE(map_move_constructor)
{
    atl::Map<int, int> src;
    src.insert(1, 10);
    src.insert(2, 20);
    src.insert(3, 30);

    atl::Map<int, int> dst(atl::move(src));

    // Destination has the data
    ASSERT_EQ(dst.size(), 3U);
    ASSERT_EQ(dst[1], 10);
    ASSERT_EQ(dst[2], 20);
    ASSERT_EQ(dst[3], 30);

    // Source is empty
    ASSERT_EQ(src.size(), 0U); // NOLINT: warns that src has been moved
}

TEST_CASE(map_move_assignment)
{
    atl::Map<int, int> src;
    src.insert(1, 10);
    src.insert(2, 20);

    atl::Map<int, int> dst;
    dst.insert(99, 99); // Will be overwritten

    dst = atl::move(src);

    // Destination has the data
    ASSERT_EQ(dst.size(), 2U);
    ASSERT_EQ(dst[1], 10);
    ASSERT_EQ(dst[2], 20);

    // Source is empty
    ASSERT_EQ(src.size(), 0U); // NOLINT
}

TEST_CASE(map_copy_constructor)
{
    atl::Map<int, int> src;
    src.insert(1, 10);
    src.insert(2, 20);

    atl::Map<int, int> dst(src);

    ASSERT_EQ(dst.size(), 2U);
    ASSERT_EQ(dst[1], 10);
    ASSERT_EQ(dst[2], 20);

    // Source unchanged
    ASSERT_EQ(src.size(), 2U);
}

TEST_CASE(map_copy_assignment)
{
    atl::Map<int, int> src;
    src.insert(1, 10);

    atl::Map<int, int> dst;
    dst.insert(99, 99);

    dst = src;

    ASSERT_EQ(dst.size(), 1U);
    ASSERT_EQ(dst[1], 10);
    ASSERT_EQ(src.size(), 1U);
}

// =============================================================================
// Additional Edge Cases (New)
// =============================================================================

TEST_CASE(map_empty_operations)
{
    atl::Map<int, int> map;

    ASSERT_TRUE(map.empty());
    ASSERT_TRUE(map.find(1) == map.end());
    map.erase(1); // Should not crash
    ASSERT_EQ(map.size(), 0U);
}

TEST_CASE(map_single_element)
{
    atl::Map<int, int> map;
    map.insert(42, 420);

    ASSERT_EQ(map.size(), 1U);
    ASSERT_FALSE(map.empty());

    auto it = map.find(42);
    ASSERT_TRUE(it != map.end());
    ASSERT_EQ(it->second, 420);

    map.erase(42);
    ASSERT_EQ(map.size(), 0U);
    ASSERT_TRUE(map.empty());
}

TEST_CASE(map_reserve)
{
    atl::Map<int, int> map;
    map.insert(1, 10);
    map.insert(2, 20);

    map.reserve(100);

    // Data preserved
    ASSERT_EQ(map.size(), 2U);
    ASSERT_EQ(map[1], 10);
    ASSERT_EQ(map[2], 20);
    ASSERT_TRUE(map.capacity() >= 100);
}

TEST_CASE(map_clear)
{
    atl::Map<int, int> map;
    for (int i = 0; i < 10; i++) {
        map.insert(i, i * 10);
    }

    ASSERT_EQ(map.size(), 10U);

    map.clear();

    ASSERT_EQ(map.size(), 0U);
    ASSERT_TRUE(map.empty());
    ASSERT_TRUE(map.find(5) == map.end());
}

TEST_CASE(map_operator_bracket_inserts_default)
{
    atl::Map<int, int> map;

    // Accessing non-existent key inserts default value
    int& ref = map[42];
    ASSERT_EQ(ref, 0); // Default int
    ASSERT_EQ(map.size(), 1U);

    // Modifying through reference works
    ref = 100;
    ASSERT_EQ(map[42], 100);
}

TEST_CASE(map_initializer_list_constructor)
{
    atl::Map<int, int> map = {{3, 30}, {1, 10}, {2, 20}};

    ASSERT_EQ(map.size(), 3U);
    ASSERT_EQ(map[1], 10);
    ASSERT_EQ(map[2], 20);
    ASSERT_EQ(map[3], 30);

    // Verify sorted order
    auto it = map.begin();
    ASSERT_EQ(it->first, 1);
    ++it;
    ASSERT_EQ(it->first, 2);
    ++it;
    ASSERT_EQ(it->first, 3);
}

TEST_CASE(map_initializer_list_assignment)
{
    atl::Map<int, int> map;
    map.insert(99, 990);

    map = {{5, 50}, {3, 30}, {7, 70}};

    ASSERT_EQ(map.size(), 3U);
    ASSERT_EQ(map[3], 30);
    ASSERT_EQ(map[5], 50);
    ASSERT_EQ(map[7], 70);

    // Old data should be gone
    auto it = map.find(99);
    ASSERT_EQ(it, map.end());
}

TEST_CASE(map_insert_at_end_order)
{
    atl::Map<int, int> map;
    // Insert in ascending order - each insert goes at end
    for (int i = 0; i < 5; i++) {
        map.insert(i, i * 10);
    }
    ASSERT_EQ(map.size(), 5U);
    // Verify all elements
    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(map[i], i * 10);
    }
}

// =============================================================================
// Pointer/Reference Stability Tests
// =============================================================================

TEST_CASE(map_pointer_reference_stability)
{
    atl::Map<int, int> map;

    // Insert the element whose address/reference we will track.
    const int tracked_key = 500;
    map.insert(tracked_key, 12345);

    // Capture a pointer and a reference to the stored value.
    int* p = &map.find(tracked_key)->second;
    int& r = map.find(tracked_key)->second;

    // Insert enough sibling keys to force multiple growths (from capacity 4).
    for (int i = 0; i < 200; i++) {
        if (i != tracked_key) {
            map.insert(i, i);
        }
    }

    // Erase a batch of siblings to trigger pointer-array shifts.
    for (int i = 0; i < 100; i++) {
        if (i != tracked_key) {
            map.erase(i);
        }
    }

    // The address must be unchanged after all that relocation.
    ASSERT_EQ(&map.find(tracked_key)->second, p);
    ASSERT_EQ(&map.find(tracked_key)->second, &r);

    // Reads through the captured handles still hit the same element.
    ASSERT_EQ(*p, 12345);
    ASSERT_EQ(r, 12345);

    // Writes through the captured handles are visible via lookup.
    r = 67890;
    ASSERT_EQ(map.find(tracked_key)->second, 67890);
    *p = 11111;
    ASSERT_EQ(map.find(tracked_key)->second, 11111);
}

// =============================================================================
// Emplace Tests
// =============================================================================

TEST_CASE(map_emplace_basic)
{
    atl::Map<int, int> map;

    auto [it, inserted] = map.emplace(5, 50);
    ASSERT_TRUE(inserted);
    ASSERT_EQ(it->first, 5);
    ASSERT_EQ(it->second, 50);
    ASSERT_EQ(map.size(), 1U);
}

TEST_CASE(map_emplace_duplicate_returns_false)
{
    atl::Map<int, int> map;

    map.emplace(5, 50);
    auto [it, inserted] = map.emplace(5, 999);

    ASSERT_FALSE(inserted);
    ASSERT_EQ(it->first, 5);
    ASSERT_EQ(it->second, 50);
    ASSERT_EQ(map.size(), 1U);
}

TEST_CASE(map_emplace_non_movable_type)
{
    atl::Map<int, ADI::dxrt::AtomicFlag> map;

    auto [it, inserted] = map.emplace(1);
    ASSERT_TRUE(inserted);
    ASSERT_EQ(it->first, 1);
    ASSERT_FALSE(it->second.test());

    it->second.test_and_set();
    ASSERT_TRUE(map.find(1)->second.test());

    auto [it2, inserted2] = map.emplace(2);
    ASSERT_TRUE(inserted2);
    ASSERT_FALSE(it2->second.test());

    // First entry's address is still stable after second insert
    ASSERT_TRUE(map.find(1)->second.test());
}

TEST_CASE(map_emplace_pointer_stability)
{
    atl::Map<int, ADI::dxrt::AtomicFlag> map;

    map.emplace(100);
    ADI::dxrt::AtomicFlag* flag_ptr = &map.find(100)->second;

    for (int i = 0; i < 50; i++) {
        if (i != 100) {
            map.emplace(i);
        }
    }

    ASSERT_EQ(&map.find(100)->second, flag_ptr);
}

TEST_CASE(map_emplace_sorted_order)
{
    atl::Map<int, int> map;

    map.emplace(5, 50);
    map.emplace(1, 10);
    map.emplace(9, 90);
    map.emplace(3, 30);

    int expected_keys[] = {1, 3, 5, 9};
    int idx = 0;
    for (auto it = map.begin(); it != map.end(); ++it) {
        ASSERT_EQ(it->first, expected_keys[idx]);
        idx++;
    }
    ASSERT_EQ(idx, 4);
}
