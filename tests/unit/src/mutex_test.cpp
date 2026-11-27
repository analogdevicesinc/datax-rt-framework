/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/mutex.hpp"

#include <stdio.h>

#include "atl/option.hpp"
#include "core/atomic.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// 1. Basic Mutex<void> Tests
// =============================================================================

TEST_CASE(mutex_void_default_construction)
{
    Mutex<void> mtx;
    // Construction succeeded if we reach here
}

TEST_CASE(mutex_void_lock_and_unlock)
{
    Mutex<void> mtx;
    {
        MutexGuard<void> guard = mtx.lock();
    }
    MutexGuard<void> guard2 = mtx.lock();
}

TEST_CASE(mutex_void_try_lock_success)
{
    Mutex<void> mtx;
    atl::Option<MutexGuard<void>> maybe_guard = mtx.try_lock();
    ASSERT_TRUE(maybe_guard.is_some());
}

TEST_CASE(mutex_void_try_lock_failure)
{
    Mutex<void> mtx;
    MutexGuard<void> guard = mtx.lock();

    auto handle = Thread::spawn([&mtx]() {
        atl::Option<MutexGuard<void>> maybe_guard = mtx.try_lock();
        return maybe_guard.is_none();
    });

    atl::Option<bool> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_TRUE(result.get_unsafe());
}

// =============================================================================
// 2. Basic Mutex<T> Tests
// =============================================================================

TEST_CASE(mutex_t_default_construction)
{
    Mutex<int> mtx;
    auto guard = mtx.lock();
    ASSERT_EQ(*guard, 0);
}

TEST_CASE(mutex_t_default_construction_tracked)
{
    reset_counters();
    {
        Mutex<Tracked> mtx;
        ASSERT_EQ(construction_count(), 1);
        auto guard = mtx.lock();
        ASSERT_EQ(guard->value, 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(mutex_t_value_construction)
{
    Mutex<int> mtx(42);
    auto guard = mtx.lock();
    ASSERT_EQ(*guard, 42);
}

TEST_CASE(mutex_t_value_construction_lifecycle)
{
    reset_counters();
    {
        Tracked t(42);
        ASSERT_EQ(construction_count(), 1);
        ASSERT_EQ(copy_count(), 0);
        ASSERT_EQ(move_count(), 0);

        Mutex<Tracked> mtx(atl::move(t));

        auto guard = mtx.lock();
        ASSERT_EQ(guard->value, 42);
    }
    ASSERT_EQ(destruction_count(), construction_count());
}

TEST_CASE(mutex_t_lock_returns_guard_with_access)
{
    Mutex<int> mtx(100);
    auto guard = mtx.lock();

    ASSERT_EQ(*guard, 100);
    ASSERT_NOT_NULL(guard.operator->());
}

TEST_CASE(mutex_t_try_lock_success)
{
    Mutex<int> mtx(55);
    atl::Option<MutexGuard<int>> maybe_guard = mtx.try_lock();

    ASSERT_TRUE(maybe_guard.is_some());
    ASSERT_EQ(*maybe_guard.get_unsafe(), 55);
}

TEST_CASE(mutex_t_try_lock_failure)
{
    Mutex<int> mtx(42);
    auto guard = mtx.lock();

    auto handle = Thread::spawn([&mtx]() {
        atl::Option<MutexGuard<int>> maybe = mtx.try_lock();
        return maybe.is_none();
    });

    atl::Option<bool> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_TRUE(result.get_unsafe());
}

TEST_CASE(mutex_t_value_modification_through_guard)
{
    Mutex<int> mtx(10);
    {
        auto guard = mtx.lock();
        *guard = 20;
    }
    {
        auto guard = mtx.lock();
        ASSERT_EQ(*guard, 20);
    }
}

// =============================================================================
// 3. MutexGuard<void> Tests
// =============================================================================

TEST_CASE(mutex_guard_void_raii_unlock)
{
    Mutex<void> mtx;
    {
        MutexGuard<void> guard = mtx.lock();
    }
    MutexGuard<void> guard2 = mtx.lock();
}

TEST_CASE(mutex_guard_void_move_construction)
{
    Mutex<void> mtx;
    MutexGuard<void> guard1 = mtx.lock();
    MutexGuard<void> guard2(atl::move(guard1));
}

TEST_CASE(mutex_guard_void_move_assignment)
{
    Mutex<void> mtx1;
    Mutex<void> mtx2;

    MutexGuard<void> guard1 = mtx1.lock();
    MutexGuard<void> guard2 = mtx2.lock();

    guard2 = atl::move(guard1);

    auto maybe = mtx2.try_lock();
    ASSERT_TRUE(maybe.is_some());
}

TEST_CASE(mutex_guard_void_self_move_assignment)
{
    Mutex<void> mtx;
    MutexGuard<void> guard = mtx.lock();
    guard = atl::move(guard);
}

TEST_CASE(mutex_guard_void_double_move)
{
    Mutex<void> mtx;
    MutexGuard<void> guard1 = mtx.lock();
    MutexGuard<void> guard2(atl::move(guard1));
    MutexGuard<void> guard3(atl::move(guard1)); // NOLINT: warns that guard1 was already moved
}

// =============================================================================
// 4. MutexGuard<T> Tests
// =============================================================================

TEST_CASE(mutex_guard_t_raii_unlock)
{
    Mutex<int> mtx(42);
    {
        MutexGuard<int> guard = mtx.lock();
    }
    auto guard2 = mtx.lock();
    ASSERT_EQ(*guard2, 42);
}

TEST_CASE(mutex_guard_t_move_construction)
{
    Mutex<int> mtx(42);
    MutexGuard<int> guard1 = mtx.lock();
    MutexGuard<int> guard2(atl::move(guard1));
    ASSERT_EQ(*guard2, 42);
}

TEST_CASE(mutex_guard_t_move_assignment)
{
    Mutex<int> mtx1(10);
    Mutex<int> mtx2(20);

    MutexGuard<int> guard1 = mtx1.lock();
    MutexGuard<int> guard2 = mtx2.lock();

    guard2 = atl::move(guard1);

    ASSERT_EQ(*guard2, 10);

    auto maybe = mtx2.try_lock();
    ASSERT_TRUE(maybe.is_some());
    ASSERT_EQ(*maybe.get_unsafe(), 20);
}

TEST_CASE(mutex_guard_t_self_assignment)
{
    Mutex<int> mtx(42);
    MutexGuard<int> guard = mtx.lock();
    guard = atl::move(guard);
    ASSERT_EQ(*guard, 42);
}

TEST_CASE(mutex_guard_t_operator_star_mutable)
{
    Mutex<int> mtx(10);
    auto guard = mtx.lock();

    int& ref = *guard;
    ref = 99;
    ASSERT_EQ(*guard, 99);
}

TEST_CASE(mutex_guard_t_operator_star_const)
{
    Mutex<int> mtx(42);
    const auto guard = mtx.lock();

    const int& ref = *guard;
    ASSERT_EQ(ref, 42);
}

TEST_CASE(mutex_guard_t_operator_arrow_mutable)
{
    Mutex<Point> mtx(Point{.x = 3, .y = 4});

    auto guard = mtx.lock();
    guard->x = 10;
    guard->y = 20;

    ASSERT_EQ(guard->x, 10);
    ASSERT_EQ(guard->y, 20);
    ASSERT_EQ(guard->sum(), 30);
}

TEST_CASE(mutex_guard_t_operator_arrow_const)
{
    Mutex<Point> mtx(Point{.x = 5, .y = 6});

    const auto guard = mtx.lock();
    ASSERT_EQ(guard->x, 5);
    ASSERT_EQ(guard->y, 6);
    ASSERT_EQ(guard->sum(), 11);
}

TEST_CASE(mutex_guard_t_access_after_move)
{
    Mutex<int> mtx(42);
    MutexGuard<int> guard1 = mtx.lock();
    MutexGuard<int> guard2(atl::move(guard1));

    int val = *guard1; // NOLINT
    ASSERT_EQ(val, 42);
}

// =============================================================================
// 5. Lifecycle Tests (with Tracked class)
// =============================================================================

TEST_CASE(mutex_lifecycle_construction_destruction)
{
    reset_counters();
    {
        Tracked t(42);
        Mutex<Tracked> mtx(atl::move(t));
    }
    ASSERT_EQ(destruction_count(), construction_count());
}

TEST_CASE(mutex_guard_move_no_extra_copies)
{
    reset_counters();
    {
        Mutex<Tracked> mtx;
        ASSERT_EQ(construction_count(), 1);

        auto guard1 = mtx.lock();
        int copies_before = copy_count();
        int moves_before = move_count();

        auto guard2 = atl::move(guard1);

        ASSERT_EQ(copy_count(), copies_before);
        ASSERT_EQ(move_count(), moves_before);
    }
}

TEST_CASE(mutex_proper_destruction_on_scope_exit)
{
    reset_counters();
    {
        Mutex<Tracked> mtx;
        ASSERT_EQ(construction_count(), 1);
        ASSERT_EQ(destruction_count(), 0);

        {
            auto guard = mtx.lock();
            guard->value = 100;
        }
        ASSERT_EQ(destruction_count(), 0);
    }
    ASSERT_EQ(destruction_count(), 1);
}

TEST_CASE(mutex_value_persists_across_locks)
{
    reset_counters();
    {
        Mutex<Tracked> mtx;

        {
            auto guard = mtx.lock();
            guard->value = 42;
        }
        {
            auto guard = mtx.lock();
            ASSERT_EQ(guard->value, 42);
            guard->value = 100;
        }
        {
            auto guard = mtx.lock();
            ASSERT_EQ(guard->value, 100);
        }
    }
    ASSERT_EQ(destruction_count(), 1);
}

// =============================================================================
// 6. Complex Type Tests
// =============================================================================

TEST_CASE(mutex_large_struct)
{
    Mutex<LargeStruct> mtx(LargeStruct(42));
    auto guard = mtx.lock();

    ASSERT_EQ(guard->data[0], 42);
    ASSERT_EQ(guard->data[63], 42);

    guard->data[32] = 100;
    ASSERT_EQ(guard->data[32], 100);
}

TEST_CASE(mutex_pointer_type)
{
    int value = 42;
    Mutex<int*> mtx(&value);

    auto guard = mtx.lock();
    ASSERT_EQ(*(*guard), 42);

    *(*guard) = 100;
    ASSERT_EQ(value, 100);

    *guard = nullptr;
    ASSERT_NULL(*guard);
}

TEST_CASE(mutex_empty_struct)
{
    struct Empty
    {};

    Mutex<Empty> mtx;
    auto guard = mtx.lock();
}

TEST_CASE(mutex_type_without_default_constructor)
{
    Mutex<NoDefault> mtx(NoDefault(42));
    auto guard = mtx.lock();
    ASSERT_EQ(guard->value, 42);
}

TEST_CASE(mutex_nested_option)
{
    Mutex<atl::Option<int>> mtx(atl::Option<int>(42));

    auto guard = mtx.lock();
    ASSERT_TRUE(guard->is_some());
    ASSERT_EQ(guard->get_unsafe(), 42);

    *guard = atl::None;
    ASSERT_TRUE(guard->is_none());

    *guard = atl::Option<int>(100);
    ASSERT_EQ(guard->get_unsafe(), 100);
}

namespace {
int mutex_double_it(int x)
{
    return x * 2;
}

int mutex_triple_it(int x)
{
    return x * 3;
}
} // anonymous namespace

TEST_CASE(mutex_function_pointer_type)
{
    using FuncPtr = int (*)(int);

    Mutex<FuncPtr> mtx(mutex_double_it);

    auto guard = mtx.lock();
    ASSERT_EQ((*guard)(5), 10);

    *guard = mutex_triple_it;
    ASSERT_EQ((*guard)(5), 15);
}

// =============================================================================
// 7. Multi-threaded Tests
// =============================================================================

TEST_CASE(mutex_contention_try_lock_fails)
{
    Mutex<int> mtx(0);

    auto main_guard = mtx.lock();

    auto handle = Thread::spawn([&mtx]() {
        atl::Option<MutexGuard<int>> maybe = mtx.try_lock();
        return maybe.is_none();
    });

    atl::Option<bool> result = handle.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_TRUE(result.get_unsafe());
}

TEST_CASE(mutex_multiple_threads_sequential_access)
{
    Mutex<int> mtx(0);

    auto h1 = Thread::spawn([&mtx]() {
        auto guard = mtx.lock();
        *guard += 1;
        return *guard;
    });

    auto h2 = Thread::spawn([&mtx]() {
        auto guard = mtx.lock();
        *guard += 1;
        return *guard;
    });

    auto h3 = Thread::spawn([&mtx]() {
        auto guard = mtx.lock();
        *guard += 1;
        return *guard;
    });

    h1.join();
    h2.join();
    h3.join();

    auto final_guard = mtx.lock();
    ASSERT_EQ(*final_guard, 3);
}

TEST_CASE(mutex_lock_ordering)
{
    Mutex<int> mtx(0);
    constexpr int ITERATIONS = 100;

    auto h1 = Thread::spawn([&mtx]() {
        for (int i = 0; i < ITERATIONS; i++) {
            auto guard = mtx.lock();
            int val = *guard;
            *guard = val + 1;
        }
    });

    auto h2 = Thread::spawn([&mtx]() {
        for (int i = 0; i < ITERATIONS; i++) {
            auto guard = mtx.lock();
            int val = *guard;
            *guard = val + 1;
        }
    });

    h1.join();
    h2.join();

    auto guard = mtx.lock();
    ASSERT_EQ(*guard, 2 * ITERATIONS);
}

TEST_CASE(mutex_void_threaded)
{
    Mutex<void> mtx;
    int shared_value = 0;

    auto h1 = Thread::spawn([&mtx, &shared_value]() {
        auto guard = mtx.lock();
        shared_value += 10;
    });

    auto h2 = Thread::spawn([&mtx, &shared_value]() {
        auto guard = mtx.lock();
        shared_value += 20;
    });

    h1.join();
    h2.join();

    ASSERT_EQ(shared_value, 30);
}

TEST_CASE(mutex_try_lock_with_contention)
{
    Mutex<int> mtx(0);
    Atomic<int> successful_locks{0};

    auto h1 = Thread::spawn([&mtx, &successful_locks]() {
        for (int i = 0; i < 50; i++) {
            auto maybe = mtx.try_lock();
            if (maybe.is_some()) {
                *maybe.get_unsafe() += 1;
                successful_locks.fetch_add(1);
            }
        }
    });

    auto h2 = Thread::spawn([&mtx, &successful_locks]() {
        for (int i = 0; i < 50; i++) {
            auto maybe = mtx.try_lock();
            if (maybe.is_some()) {
                *maybe.get_unsafe() += 1;
                successful_locks.fetch_add(1);
            }
        }
    });

    h1.join();
    h2.join();

    auto guard = mtx.lock();
    ASSERT_EQ(*guard, successful_locks.load());
}

// =============================================================================
// 8. Edge Cases
// =============================================================================

TEST_CASE(mutex_guard_move_chain)
{
    Mutex<int> mtx(42);

    auto g1 = mtx.lock();
    auto g2 = atl::move(g1);
    auto g3 = atl::move(g2);
    MutexGuard<int> g4 = atl::move(g3);

    ASSERT_EQ(*g4, 42);

    *g4 = 100;
    ASSERT_EQ(*g4, 100);
}

TEST_CASE(mutex_immediate_relock)
{
    Mutex<int> mtx(0);

    for (int i = 0; i < 100; i++) {
        auto guard = mtx.lock();
        *guard += 1;
    }

    auto guard = mtx.lock();
    ASSERT_EQ(*guard, 100);
}

TEST_CASE(mutex_guard_scope_nesting)
{
    Mutex<int> mtx1(10);
    Mutex<int> mtx2(20);

    {
        auto guard1 = mtx1.lock();
        {
            auto guard2 = mtx2.lock();
            *guard1 = *guard2;
        }

        auto maybe = mtx2.try_lock();
        ASSERT_TRUE(maybe.is_some());
    }

    auto guard1 = mtx1.lock();
    ASSERT_EQ(*guard1, 20);
}

TEST_CASE(mutex_void_multiple_sequential_locks)
{
    Mutex<void> mtx;

    for (int i = 0; i < 100; i++) {
        auto guard = mtx.lock();
    }

    auto guard = mtx.lock();
}

TEST_CASE(mutex_complex_struct)
{
    struct Complex
    {
        int a;
        double b;
        char c[32];

        void set(int val)
        {
            a = val;
            b = val * 1.5;
            for (int i = 0; i < 31; i++) {
                c[i] = static_cast<char>('A' + (val % 26));
            }
            c[31] = '\0';
        }
    };

    Mutex<Complex> mtx;
    {
        auto guard = mtx.lock();
        guard->set(10);
    }
    {
        auto guard = mtx.lock();
        ASSERT_EQ(guard->a, 10);
        ASSERT_EQ(guard->b, 15.0);
        ASSERT_EQ(guard->c[0], 'K');
    }
}

TEST_CASE(mutex_bool_type)
{
    Mutex<bool> mtx(false);

    {
        auto guard = mtx.lock();
        ASSERT_FALSE(*guard);
        *guard = true;
    }
    {
        auto guard = mtx.lock();
        ASSERT_TRUE(*guard);
    }
}

TEST_CASE(mutex_char_type)
{
    Mutex<char> mtx('A');

    auto guard = mtx.lock();
    ASSERT_EQ(*guard, 'A');
    *guard = 'Z';
    ASSERT_EQ(*guard, 'Z');
}
