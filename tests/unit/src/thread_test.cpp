/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/thread.hpp"

#include <stdio.h>

#include "framework/test_entry.hpp"

using namespace ADI::dxrt;
using namespace testing;

// Counter for tracking thread executions
namespace {
int g_execution_count = 0;

void reset_execution_count()
{
    g_execution_count = 0;
}
} // anonymous namespace

// =============================================================================
// Basic spawn and join tests
// =============================================================================

TEST_CASE(thread_spawn_with_return_value)
{
    auto handle = Thread::spawn([]() { return 42; });

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 42);
}

TEST_CASE(thread_spawn_void_function)
{
    reset_execution_count();

    auto handle = Thread::spawn([]() { g_execution_count = 1; });

    atl::Option<void> joined = handle.join();
    ASSERT_TRUE(joined.is_some());
    ASSERT_EQ(g_execution_count, 1);
}

TEST_CASE(thread_spawn_with_capture)
{
    int captured = 10;

    auto handle = Thread::spawn([&captured]() {
        captured = captured * 2;
        return captured;
    });

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 20);
    ASSERT_EQ(captured, 20);
}

TEST_CASE(thread_spawn_with_value_capture)
{
    int value = 5;

    auto handle = Thread::spawn([value]() { return value * value; });

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 25);
}

// =============================================================================
// Move semantics tests
// =============================================================================

TEST_CASE(thread_join_handle_move_construction)
{
    auto h1 = Thread::spawn([]() { return 123; });

    auto h2 = atl::move(h1);

    ASSERT_FALSE(h1.is_joinable()); // NOLINT
    ASSERT_TRUE(h2.is_joinable());

    atl::Option<int> result = h2.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 123);
}

TEST_CASE(thread_join_handle_move_assignment)
{
    auto h1 = Thread::spawn([]() { return 111; });
    auto h2 = Thread::spawn([]() { return 222; });

    h2 = atl::move(h1);

    ASSERT_FALSE(h1.is_joinable()); // NOLINT
    ASSERT_TRUE(h2.is_joinable());

    atl::Option<int> result = h2.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 111);
}

// =============================================================================
// Destructor behavior tests
// =============================================================================

TEST_CASE(thread_destructor_implicit_join)
{
    reset_execution_count();

    {
        auto handle = Thread::spawn([]() { g_execution_count = 42; });
    }

    ASSERT_EQ(g_execution_count, 42);
}

// =============================================================================
// Builder tests
// =============================================================================

TEST_CASE(thread_builder_stack_size)
{
    auto handle = Thread::Builder().stack_size(65536).spawn([]() { return 99; });

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 99);
}

TEST_CASE(thread_builder_name)
{
    auto handle = Thread::Builder().name("test-worker").spawn([]() { return 1; });

    handle.join();
}

TEST_CASE(thread_builder_chaining)
{
    auto handle =
        Thread::Builder().stack_size(32768).name("chained-worker").spawn([]() { return 42; });

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 42);
}

TEST_CASE(thread_builder_void_return)
{
    reset_execution_count();

    auto handle = Thread::Builder().stack_size(16384).spawn([]() { g_execution_count = 100; });

    atl::Option<void> joined = handle.join();
    ASSERT_TRUE(joined.is_some());
    ASSERT_EQ(g_execution_count, 100);
}

// =============================================================================
// Edge cases and stress tests
// =============================================================================

TEST_CASE(thread_multiple_threads)
{
    auto h1 = Thread::spawn([]() { return 1; });
    auto h2 = Thread::spawn([]() { return 2; });
    auto h3 = Thread::spawn([]() { return 3; });

    atl::Option<int> r1 = h1.join();
    atl::Option<int> r2 = h2.join();
    atl::Option<int> r3 = h3.join();

    ASSERT_EQ(r1.get_unsafe(), 1);
    ASSERT_EQ(r2.get_unsafe(), 2);
    ASSERT_EQ(r3.get_unsafe(), 3);
}

TEST_CASE(thread_join_already_joined)
{
    auto handle = Thread::spawn([]() { return 42; });

    atl::Option<int> result1 = handle.join();
    ASSERT_TRUE(result1.is_some());

    atl::Option<int> result2 = handle.join();
    ASSERT_TRUE(result2.is_none());
}

TEST_CASE(thread_join_void_already_joined)
{
    auto handle = Thread::spawn([]() {
        // void function
    });

    atl::Option<void> result1 = handle.join();
    ASSERT_TRUE(result1.is_some());

    atl::Option<void> result2 = handle.join();
    ASSERT_TRUE(result2.is_none());
}

TEST_CASE(thread_is_joinable)
{
    auto handle = Thread::spawn([]() { return 1; });

    ASSERT_TRUE(handle.is_joinable());

    handle.join();

    ASSERT_FALSE(handle.is_joinable());
}

TEST_CASE(thread_complex_return_type)
{
    struct Result
    {
        int a;
        int b;

        [[nodiscard]] int sum() const { return a + b; }
    };

    auto handle = Thread::spawn([]() { return Result{.a = 10, .b = 20}; });

    atl::Option<Result> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe().sum(), 30);
}

TEST_CASE(thread_functor)
{
    struct Adder
    {
        int value;

        int operator()() const { return value + 100; }
    };

    Adder adder{42};
    auto handle = Thread::spawn(adder);

    atl::Option<int> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 142);
}
