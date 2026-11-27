/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#include "atl/function.hpp"

#include "atl/memory.hpp"
#include "framework/test_entry.hpp"

using namespace atl;
using namespace testing;

static_assert(sizeof(Function<void()>) == 32, "Function should be 32 bytes");

// =============================================================================
// Test Helpers
// =============================================================================

namespace {

int g_call_count = 0;
int g_last_result = 0;

void reset_call_counters()
{
    g_call_count = 0;
    g_last_result = 0;
}

int free_function_add(int a, int b)
{
    g_call_count++;
    return a + b;
}

void free_function_void()
{
    g_call_count++;
}

struct Functor
{
    int offset;

    explicit Functor(int o = 0) : offset(o) {}

    int operator()(int x) const
    {
        g_call_count++;
        return x + offset;
    }
};

struct MutableFunctor
{
    int state;

    explicit MutableFunctor(int s = 0) : state(s) {}

    int operator()(int x)
    {
        g_call_count++;
        state += x;
        return state;
    }
};

struct LargeFunctor
{
    char data[64]; // Larger than default SBO (24 bytes on 64-bit)
    int value;

    explicit LargeFunctor(int v) : value(v)
    {
        for (int i = 0; i < 64; ++i) {
            data[i] = static_cast<char>(i);
        }
    }

    int operator()() const
    {
        g_call_count++;
        return value;
    }
};

// Stateful functor that tracks destruction
int g_functor_destruct_count = 0;

struct TrackedFunctor
{
    int id;

    explicit TrackedFunctor(int i) : id(i) {}

    TrackedFunctor(const TrackedFunctor&) = delete;
    TrackedFunctor& operator=(const TrackedFunctor&) = delete;

    TrackedFunctor(TrackedFunctor&& other) noexcept : id(other.id) { other.id = -1; }

    TrackedFunctor& operator=(TrackedFunctor&& other) noexcept
    {
        id = other.id;
        other.id = -1;
        return *this;
    }

    ~TrackedFunctor()
    {
        if (id >= 0) {
            g_functor_destruct_count++;
        }
    }

    int operator()() const
    {
        g_call_count++;
        return id;
    }
};

} // anonymous namespace

// =============================================================================
// Construction Tests
// =============================================================================

TEST_CASE(function_default_construction)
{
    Function<void()> f1;
    Function<int(int)> f2;

    ASSERT_FALSE(f1);
    ASSERT_FALSE(f2);
    ASSERT_TRUE(f1 == nullptr);
    ASSERT_TRUE(f2 == nullptr);
}

TEST_CASE(function_nullptr_construction)
{
    Function<void()> f1(nullptr);
    Function<int(int, int)> f2 = nullptr;

    ASSERT_FALSE(f1);
    ASSERT_FALSE(f2);
}

TEST_CASE(function_from_function_pointer)
{
    reset_call_counters();

    Function<int(int, int)> f = free_function_add;
    ASSERT_TRUE(f);
    ASSERT_FALSE(f == nullptr);

    int result = f(3, 4);
    ASSERT_EQ(result, 7);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_from_function_pointer_void)
{
    reset_call_counters();

    Function<void()> f = free_function_void;
    ASSERT_TRUE(f);

    f();
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_from_lambda)
{
    reset_call_counters();

    int multiplier = 10;
    Function<int(int)> f = [multiplier](int x) {
        g_call_count++;
        return x * multiplier;
    };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(7), 70);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_from_stateless_lambda)
{
    reset_call_counters();

    Function<int(int, int)> f = [](int a, int b) {
        g_call_count++;
        return a + b;
    };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(5, 3), 8);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_from_functor)
{
    reset_call_counters();

    Function<int(int)> f = Functor{100};

    ASSERT_TRUE(f);
    ASSERT_EQ(f(5), 105);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_from_mutable_functor)
{
    reset_call_counters();

    Function<int(int)> f = MutableFunctor{10};

    ASSERT_TRUE(f);
    ASSERT_EQ(f(5), 15); // 10 + 5
    ASSERT_EQ(f(3), 18); // 15 + 3
    ASSERT_EQ(g_call_count, 2);
}

// =============================================================================
// Move Semantics Tests
// =============================================================================

TEST_CASE(function_move_construction)
{
    reset_call_counters();

    Function<int(int)> f1 = [](int x) {
        g_call_count++;
        return x * 2;
    };
    ASSERT_TRUE(f1);

    Function<int(int)> f2(atl::move(f1));
    ASSERT_FALSE(f1);
    ASSERT_TRUE(f2);

    ASSERT_EQ(f2(10), 20);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_move_assignment)
{
    reset_call_counters();

    Function<int(int)> f1 = Functor{50};
    Function<int(int)> f2 = Functor{100};

    f2 = atl::move(f1);
    ASSERT_FALSE(f1);
    ASSERT_TRUE(f2);

    ASSERT_EQ(f2(10), 60); // 10 + 50
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_move_to_empty)
{
    reset_call_counters();

    Function<int()> f1 = []() {
        g_call_count++;
        return 42;
    };
    Function<int()> f2;

    f2 = atl::move(f1);
    ASSERT_FALSE(f1);
    ASSERT_TRUE(f2);
    ASSERT_EQ(f2(), 42);
}

TEST_CASE(function_self_move_assignment)
{
    reset_call_counters();

    Function<int()> f = []() {
        g_call_count++;
        return 99;
    };

    f = atl::move(f);
    // After self-move, behavior is implementation-defined but should not crash
    // Our implementation preserves the function
    ASSERT_TRUE(f);
    ASSERT_EQ(f(), 99);
}

TEST_CASE(function_nullptr_assignment)
{
    reset_call_counters();
    g_functor_destruct_count = 0;

    {
        Function<int()> f = TrackedFunctor{42};
        ASSERT_TRUE(f);

        f = nullptr;
        ASSERT_FALSE(f);
        ASSERT_EQ(g_functor_destruct_count, 1);
    }
}

// =============================================================================
// SBO vs Heap Allocation Tests
// =============================================================================

TEST_CASE(function_small_callable_sbo)
{
    // Small lambda should fit in SBO (32 bytes default)
    int capture = 42;
    Function<int()> f = [capture]() { return capture; };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(), 42);
}

TEST_CASE(function_large_callable_heap)
{
    reset_call_counters();

    // LargeFunctor is 68 bytes, exceeds 32-byte SBO
    Function<int()> f = LargeFunctor{123};

    ASSERT_TRUE(f);
    ASSERT_EQ(f(), 123);
    ASSERT_EQ(g_call_count, 1);
}

TEST_CASE(function_large_lambda_heap)
{
    // Lambda capturing large array should go to heap
    char big[64] = {};
    big[0] = 'X';

    Function<char()> f = [big]() { return big[0]; };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(), 'X');
}

// =============================================================================
// Move-Only Capture Tests
// =============================================================================

TEST_CASE(function_move_only_capture_unique_ptr)
{
    auto ptr = make_unique<int>(42);

    Function<int()> f = [p = atl::move(ptr)]() { return *p; };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(), 42);
}

TEST_CASE(function_move_only_capture_tracked)
{
    reset_counters();
    g_functor_destruct_count = 0;

    {
        Function<int()> f = TrackedFunctor{789};
        ASSERT_TRUE(f);
        ASSERT_EQ(f(), 789);
    }

    // TrackedFunctor should be destroyed when function is destroyed
    ASSERT_EQ(g_functor_destruct_count, 1);
}

TEST_CASE(function_move_only_lambda)
{
    reset_counters();

    {
        auto ptr = make_unique<TrackedNoCopy>(123);

        Function<int()> f = [p = atl::move(ptr)]() { return p->value; };

        ASSERT_TRUE(f);
        ASSERT_EQ(f(), 123);
        ASSERT_EQ(destruction_count(), 0);
    }

    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// Destruction Tests
// =============================================================================

TEST_CASE(function_destructor_calls_callable_destructor)
{
    g_functor_destruct_count = 0;

    {
        Function<int()> f = TrackedFunctor{1};
        ASSERT_EQ(g_functor_destruct_count, 0);
    }

    ASSERT_EQ(g_functor_destruct_count, 1);
}

TEST_CASE(function_destructor_heap_allocated)
{
    g_functor_destruct_count = 0;

    {
        // Large functor forces heap allocation
        struct LargeTracked
        {
            char padding[64];
            int id;

            explicit LargeTracked(int i) : id(i) {}

            LargeTracked(LargeTracked&& other) noexcept : id(other.id) { other.id = -1; }

            ~LargeTracked()
            {
                if (id >= 0) {
                    g_functor_destruct_count++;
                }
            }

            int operator()() const { return id; }
        };

        Function<int()> f = LargeTracked{42};
        ASSERT_EQ(f(), 42);
        ASSERT_EQ(g_functor_destruct_count, 0);
    }

    ASSERT_EQ(g_functor_destruct_count, 1);
}

// =============================================================================
// Invocation Tests
// =============================================================================

TEST_CASE(function_multiple_invocations)
{
    reset_call_counters();

    Function<int(int)> f = [](int x) {
        g_call_count++;
        return x * x;
    };

    ASSERT_EQ(f(2), 4);
    ASSERT_EQ(f(3), 9);
    ASSERT_EQ(f(4), 16);
    ASSERT_EQ(g_call_count, 3);
}

TEST_CASE(function_void_return)
{
    reset_call_counters();

    Function<void(int)> f = [](int x) {
        g_call_count++;
        g_last_result = x * 2;
    };

    f(21);
    ASSERT_EQ(g_call_count, 1);
    ASSERT_EQ(g_last_result, 42);
}

TEST_CASE(function_reference_parameters)
{
    int value = 10;

    Function<void(int&)> f = [](int& x) { x *= 2; };

    f(value);
    ASSERT_EQ(value, 20);

    f(value);
    ASSERT_EQ(value, 40);
}

TEST_CASE(function_const_reference_parameters)
{
    Function<int(const int&)> f = [](const int& x) { return x + 1; };

    int value = 99;
    ASSERT_EQ(f(value), 100);
}

TEST_CASE(function_multiple_parameters)
{
    Function<int(int, int, int, int)> f = [](int a, int b, int c, int d) { return a + b + c + d; };

    ASSERT_EQ(f(1, 2, 3, 4), 10);
}

// =============================================================================
// Swap Tests
// =============================================================================

TEST_CASE(function_swap_member)
{
    reset_call_counters();

    Function<int()> f1 = []() {
        g_call_count++;
        return 1;
    };
    Function<int()> f2 = []() {
        g_call_count++;
        return 2;
    };

    f1.swap(f2);

    ASSERT_EQ(f1(), 2);
    ASSERT_EQ(f2(), 1);
    ASSERT_EQ(g_call_count, 2);
}

TEST_CASE(function_swap_with_empty)
{
    Function<int()> f1 = []() { return 42; };
    Function<int()> f2;

    f1.swap(f2);

    ASSERT_FALSE(f1);
    ASSERT_TRUE(f2);
    ASSERT_EQ(f2(), 42);
}

TEST_CASE(function_swap_both_empty)
{
    Function<void()> f1;
    Function<void()> f2;

    f1.swap(f2);

    ASSERT_FALSE(f1);
    ASSERT_FALSE(f2);
}

// =============================================================================
// Edge Cases
// =============================================================================

TEST_CASE(function_reassignment)
{
    reset_call_counters();
    g_functor_destruct_count = 0;

    Function<int()> f = TrackedFunctor{1};
    ASSERT_EQ(f(), 1);
    ASSERT_EQ(g_functor_destruct_count, 0);

    // Reassign - old functor should be destroyed
    f = TrackedFunctor{2};
    ASSERT_EQ(g_functor_destruct_count, 1);
    ASSERT_EQ(f(), 2);

    // Reassign again
    f = TrackedFunctor{3};
    ASSERT_EQ(g_functor_destruct_count, 2);
    ASSERT_EQ(f(), 3);
}

TEST_CASE(function_chain_moves)
{
    Function<int()> f1 = []() { return 1; };
    Function<int()> f2 = atl::move(f1);
    Function<int()> f3 = atl::move(f2);
    Function<int()> f4 = atl::move(f3);

    ASSERT_FALSE(f1);
    ASSERT_FALSE(f2);
    ASSERT_FALSE(f3);
    ASSERT_TRUE(f4);
    ASSERT_EQ(f4(), 1);
}

TEST_CASE(function_sbo_to_heap_move)
{
    reset_call_counters();

    Function<int()> f1 = []() {
        g_call_count++;
        return 10;
    };
    ASSERT_EQ(f1(), 10);

    Function<int()> f2 = LargeFunctor{100}; // Large, heap
    ASSERT_EQ(f2(), 100);

    // Move SBO into heap slot
    f2 = atl::move(f1);
    ASSERT_FALSE(f1);
    ASSERT_TRUE(f2);
    ASSERT_EQ(f2(), 10);
}

TEST_CASE(function_heap_to_sbo_move)
{
    reset_call_counters();

    Function<int()> f1 = LargeFunctor{200}; // Large, heap
    Function<int()> f2 = []() { return 42; }; // Small, SBO

    ASSERT_EQ(f1(), 200);
    ASSERT_EQ(f2(), 42);

    // Move heap into SBO slot
    f2 = atl::move(f1);
    ASSERT_FALSE(f1);
    ASSERT_EQ(f2(), 200);
}

// =============================================================================
// Const Correctness Tests
// =============================================================================

TEST_CASE(function_const_invocation)
{
    const Function<int(int)> f = [](int x) { return x + 1; };

    ASSERT_TRUE(f);
    ASSERT_EQ(f(10), 11);
}

TEST_CASE(function_const_operator_bool)
{
    const Function<void()> f1 = []() {};
    const Function<void()> f2{};

    ASSERT_TRUE(f1);
    ASSERT_FALSE(f2);
}

// =============================================================================
// Stateful Callable Tests
// =============================================================================

TEST_CASE(function_stateful_lambda_modification)
{
    int counter = 0;

    Function<int()> f = [&counter]() { return ++counter; };

    ASSERT_EQ(f(), 1);
    ASSERT_EQ(f(), 2);
    ASSERT_EQ(f(), 3);
    ASSERT_EQ(counter, 3);
}

TEST_CASE(function_captured_unique_ptr_modification)
{
    auto ptr = make_unique<int>(0);

    Function<int()> f = [p = atl::move(ptr)]() mutable {
        (*p)++;
        return *p;
    };

    ASSERT_EQ(f(), 1);
    ASSERT_EQ(f(), 2);
    ASSERT_EQ(f(), 3);
}

// =============================================================================
// Type Deduction Tests
// =============================================================================

TEST_CASE(function_different_signatures)
{
    // No args, no return
    Function<void()> f1 = []() {};
    ASSERT_TRUE(f1);

    // Args, no return
    Function<void(int, double)> f2 = [](int, double) {};
    ASSERT_TRUE(f2);

    // No args, return
    Function<int()> f3 = []() { return 42; };
    ASSERT_TRUE(f3);
    ASSERT_EQ(f3(), 42);

    // Args, return
    Function<double(int, int)> f4 = [](int a, int b) { return static_cast<double>(a) / b; };
    ASSERT_TRUE(f4);
    ASSERT_APPROX_EQ(f4(10, 4), 2.5, 0.001);
}

// =============================================================================
// Trivially Destructible Optimization Tests
// =============================================================================

TEST_CASE(function_trivially_destructible_function_pointer)
{
    // Function pointers are trivially destructible - destroy() should be nullptr
    g_functor_destruct_count = 0;

    {
        Function<int(int, int)> f = free_function_add;
        ASSERT_TRUE(f);
        ASSERT_EQ(f(3, 4), 7);
    }
    // No destructor tracking needed - type is trivially destructible
}

TEST_CASE(function_trivially_destructible_stateless_lambda)
{
    // Stateless lambdas decay to function pointers - trivially destructible
    Function<int(int)> f = [](int x) { return x * 2; };
    ASSERT_TRUE(f);
    ASSERT_EQ(f(21), 42);
}

TEST_CASE(function_large_trivially_destructible)
{
    // Large but trivially destructible - heap allocated, no destroy call needed
    struct LargeTrivial
    {
        char data[64];
        int value;

        int operator()() const { return value; }
    };

    static_assert(is_trivially_destructible_v<LargeTrivial>);

    Function<int()> f = LargeTrivial{.data = {}, .value = 42};
    ASSERT_EQ(f(), 42);
}
