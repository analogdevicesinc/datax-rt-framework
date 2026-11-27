/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "atl/queue.hpp"

#include "framework/test_entry.hpp"

using namespace testing;

// =============================================================================
// Basic Tests
// =============================================================================

TEST_CASE(queue_push_pop_basic)
{
    atl::Queue<int> q;

    ASSERT_TRUE(q.empty());
    ASSERT_EQ(q.size(), 0U);

    q.push(1);
    q.push(2);
    q.push(3);

    ASSERT_FALSE(q.empty());
    ASSERT_EQ(q.size(), 3U);
    ASSERT_EQ(q.front(), 1);

    auto v1 = q.pop();
    ASSERT_TRUE(v1.is_some());
    ASSERT_EQ(v1.get_unsafe(), 1);
    ASSERT_EQ(q.size(), 2U);

    auto v2 = q.pop();
    ASSERT_TRUE(v2.is_some());
    ASSERT_EQ(v2.get_unsafe(), 2);

    auto v3 = q.pop();
    ASSERT_TRUE(v3.is_some());
    ASSERT_EQ(v3.get_unsafe(), 3);

    ASSERT_TRUE(q.empty());
}

TEST_CASE(queue_pop_empty)
{
    atl::Queue<int> q;

    auto result = q.pop();
    ASSERT_TRUE(result.is_none());
}

TEST_CASE(queue_emplace)
{
    atl::Queue<Tracked> q;
    reset_counters();

    Tracked& ref = q.emplace(42);

    ASSERT_EQ(construction_count(), 1);
    ASSERT_EQ(copy_count(), 0);
    ASSERT_EQ(move_count(), 0);
    ASSERT_EQ(ref.value, 42);
    ASSERT_EQ(q.front().get_unsafe().value, 42);
}

TEST_CASE(queue_clear)
{
    atl::Queue<int> q;
    q.push(1);
    q.push(2);
    q.push(3);

    q.clear();

    ASSERT_TRUE(q.empty());
    ASSERT_EQ(q.size(), 0U);
}

// =============================================================================
// Block Boundary Tests
// =============================================================================

TEST_CASE(queue_block_boundary_push)
{
    atl::Queue<int, 4> q; // BlockSize = 4

    // Push more than one block worth
    for (int i = 0; i < 10; ++i) {
        q.push(i);
    }

    ASSERT_EQ(q.size(), 10U);

    // Pop all and verify order
    for (int i = 0; i < 10; ++i) {
        auto v = q.pop();
        ASSERT_TRUE(v.is_some());
        ASSERT_EQ(v.get_unsafe(), i);
    }

    ASSERT_TRUE(q.empty());
}

TEST_CASE(queue_block_reuse)
{
    atl::Queue<int, 4> q;

    // Fill one block
    for (int i = 0; i < 4; ++i) {
        q.push(i);
    }

    // Pop all - block should go to free list
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(q.pop().is_some());
    }

    ASSERT_TRUE(q.empty());

    // Push again - should reuse the freed block
    for (int i = 10; i < 14; ++i) {
        q.push(i);
    }

    ASSERT_EQ(q.size(), 4U);
    ASSERT_EQ(q.front(), 10);
}

TEST_CASE(queue_mid_block_empty)
{
    atl::Queue<int, 8> q;

    // Push less than a full block
    q.push(1);
    q.push(2);
    q.push(3);

    // Pop all - should free block mid-way
    ASSERT_EQ(q.pop().get_unsafe(), 1);
    ASSERT_EQ(q.pop().get_unsafe(), 2);
    ASSERT_EQ(q.pop().get_unsafe(), 3);

    ASSERT_TRUE(q.empty());
}

// =============================================================================
// Move Semantics Tests
// =============================================================================

TEST_CASE(queue_move_constructor)
{
    atl::Queue<int> q1;
    q1.push(1);
    q1.push(2);
    q1.push(3);

    atl::Queue<int> q2(atl::move(q1));

    ASSERT_TRUE(q1.empty());
    ASSERT_EQ(q2.size(), 3U);
    ASSERT_EQ(q2.pop().get_unsafe(), 1);
    ASSERT_EQ(q2.pop().get_unsafe(), 2);
    ASSERT_EQ(q2.pop().get_unsafe(), 3);
}

TEST_CASE(queue_move_assignment)
{
    atl::Queue<int> q1;
    q1.push(1);
    q1.push(2);

    atl::Queue<int> q2;
    q2.push(99);

    q2 = atl::move(q1);

    ASSERT_TRUE(q1.empty());
    ASSERT_EQ(q2.size(), 2U);
    ASSERT_EQ(q2.pop().get_unsafe(), 1);
    ASSERT_EQ(q2.pop().get_unsafe(), 2);
}

// =============================================================================
// Lifecycle Tests
// =============================================================================

TEST_CASE(queue_lifecycle_invariants)
{
    reset_counters();
    {
        atl::Queue<Tracked, 4> q;

        for (int i = 0; i < 10; ++i) {
            q.emplace(i);
        }

        for (int i = 0; i < 5; ++i) {
            ASSERT_TRUE(q.pop().is_some());
        }

        for (int i = 10; i < 15; ++i) {
            q.emplace(i);
        }
    }
    ASSERT_EQ(construction_count(), destruction_count());
}

TEST_CASE(queue_lifecycle_clear)
{
    reset_counters();
    {
        atl::Queue<Tracked> q;
        q.emplace(1);
        q.emplace(2);
        q.emplace(3);
        q.clear();
        q.emplace(4);
    }
    ASSERT_EQ(construction_count(), destruction_count());
}

TEST_CASE(queue_lifecycle_move)
{
    reset_counters();
    {
        atl::Queue<Tracked> q1;
        q1.emplace(1);
        q1.emplace(2);

        atl::Queue<Tracked> q2(atl::move(q1));

        q2.emplace(3);
        ASSERT_TRUE(q2.pop().is_some());
    }
    ASSERT_EQ(construction_count(), destruction_count());
}
