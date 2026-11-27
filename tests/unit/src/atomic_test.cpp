/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/atomic.hpp"

#include <stdint.h>

#include "core/thread.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;
using namespace testing;

// =============================================================================
// 1. Single-threaded Correctness
// =============================================================================

TEST_CASE(atomic_default_construction_int)
{
    Atomic<int> a;
    ASSERT_EQ(a.load(), 0);
}

TEST_CASE(atomic_value_construction_int)
{
    Atomic<int> a(42);
    ASSERT_EQ(a.load(), 42);
}

TEST_CASE(atomic_value_construction_bool)
{
    Atomic<bool> a(true);
    ASSERT_TRUE(a.load());
}

TEST_CASE(atomic_value_construction_uint32)
{
    Atomic<uint32_t> a(0xDEADBEEF);
    ASSERT_EQ(a.load(), 0xDEADBEEF);
}

TEST_CASE(atomic_value_construction_pointer)
{
    int x = 99;
    Atomic<int*> a(&x);
    ASSERT_EQ(a.load(), &x);
}

TEST_CASE(atomic_store_load_roundtrip)
{
    Atomic<int> a(0);
    a.store(123);
    ASSERT_EQ(a.load(), 123);

    a.store(-1);
    ASSERT_EQ(a.load(), -1);
}

TEST_CASE(atomic_exchange_returns_prior_value)
{
    Atomic<int> a(10);
    int old = a.exchange(20);
    ASSERT_EQ(old, 10);
    ASSERT_EQ(a.load(), 20);
}

TEST_CASE(atomic_compare_exchange_strong_success)
{
    Atomic<int> a(5);
    int expected = 5;
    bool ok = a.compare_exchange_strong(expected, 10);
    ASSERT_TRUE(ok);
    ASSERT_EQ(a.load(), 10);
    ASSERT_EQ(expected, 5);
}

TEST_CASE(atomic_compare_exchange_strong_failure)
{
    Atomic<int> a(5);
    int expected = 99;
    bool ok = a.compare_exchange_strong(expected, 10);
    ASSERT_FALSE(ok);
    ASSERT_EQ(a.load(), 5);
    ASSERT_EQ(expected, 5);
}

TEST_CASE(atomic_compare_exchange_weak_cas_loop)
{
    Atomic<int> a(6);
    int expected = a.load();
    while (!a.compare_exchange_weak(expected, expected * 7)) {}
    ASSERT_EQ(a.load(), 42);
}

TEST_CASE(atomic_fetch_add_basic)
{
    Atomic<int> a(10);
    int old = a.fetch_add(5);
    ASSERT_EQ(old, 10);
    ASSERT_EQ(a.load(), 15);
}

TEST_CASE(atomic_fetch_sub_basic)
{
    Atomic<int> a(10);
    int old = a.fetch_sub(3);
    ASSERT_EQ(old, 10);
    ASSERT_EQ(a.load(), 7);
}

TEST_CASE(atomic_fetch_and_basic)
{
    Atomic<uint32_t> a(0xFF);
    uint32_t old = a.fetch_and(0x0F);
    ASSERT_EQ(old, 0xFFu);
    ASSERT_EQ(a.load(), 0x0Fu);
}

TEST_CASE(atomic_fetch_or_basic)
{
    Atomic<uint32_t> a(0x0F);
    uint32_t old = a.fetch_or(0xF0);
    ASSERT_EQ(old, 0x0Fu);
    ASSERT_EQ(a.load(), 0xFFu);
}

TEST_CASE(atomic_fetch_xor_basic)
{
    Atomic<uint32_t> a(0xFF);
    uint32_t old = a.fetch_xor(0x0F);
    ASSERT_EQ(old, 0xFFu);
    ASSERT_EQ(a.load(), 0xF0u);
}

TEST_CASE(atomic_unsigned_wraparound)
{
    Atomic<uint32_t> a(0xFFFFFFFF);
    uint32_t old = a.fetch_add(1);
    ASSERT_EQ(old, 0xFFFFFFFF);
    ASSERT_EQ(a.load(), 0u);
}

TEST_CASE(atomic_memory_order_variants_compile)
{
    Atomic<int> a(0);
    a.store(1, MemoryOrder::Release);
    int v = a.load(MemoryOrder::Acquire);
    ASSERT_EQ(v, 1);

    a.exchange(2, MemoryOrder::AcqRel);
    ASSERT_EQ(a.load(MemoryOrder::Relaxed), 2);
}

TEST_CASE(atomic_lock_free_sanity)
{
    static_assert(atomic_is_always_lock_free<int>);
    static_assert(atomic_is_always_lock_free<uint32_t>);
    static_assert(atomic_is_always_lock_free<bool>);
}

// =============================================================================
// 2. Multithreaded Stress
// =============================================================================

static constexpr int K = 100000;

TEST_CASE(atomic_concurrent_counter)
{
    Atomic<uint32_t> counter(0);

    auto h1 = Thread::spawn([&counter]() {
        for (int i = 0; i < K; i++) {
            counter.fetch_add(1);
        }
    });
    auto h2 = Thread::spawn([&counter]() {
        for (int i = 0; i < K; i++) {
            counter.fetch_add(1);
        }
    });
    auto h3 = Thread::spawn([&counter]() {
        for (int i = 0; i < K; i++) {
            counter.fetch_add(1);
        }
    });
    auto h4 = Thread::spawn([&counter]() {
        for (int i = 0; i < K; i++) {
            counter.fetch_add(1);
        }
    });

    h1.join();
    h2.join();
    h3.join();
    h4.join();

    ASSERT_EQ(counter.load(), static_cast<uint32_t>(4) * K);
}

TEST_CASE(atomic_cas_producer_consumer)
{
    constexpr int INITIAL = 10000;
    Atomic<int> pool(INITIAL);
    int claims[4] = {0, 0, 0, 0};

    auto worker = [&pool](int* my_claims) {
        while (true) {
            int expected = pool.load(MemoryOrder::Relaxed);
            if (expected <= 0) {
                break;
            }
            if (pool.compare_exchange_weak(
                    expected, expected - 1, MemoryOrder::AcqRel, MemoryOrder::Relaxed
                )) {
                (*my_claims)++;
            }
        }
    };

    auto h1 = Thread::spawn([&worker, &claims]() { worker(&claims[0]); });
    auto h2 = Thread::spawn([&worker, &claims]() { worker(&claims[1]); });
    auto h3 = Thread::spawn([&worker, &claims]() { worker(&claims[2]); });
    auto h4 = Thread::spawn([&worker, &claims]() { worker(&claims[3]); });

    h1.join();
    h2.join();
    h3.join();
    h4.join();

    int total = claims[0] + claims[1] + claims[2] + claims[3];
    ASSERT_EQ(total, INITIAL);
    ASSERT_EQ(pool.load(), 0);
}

TEST_CASE(atomic_acquire_release_handoff)
{
    Atomic<int> flag(0);
    int payload = 0;

    auto producer = Thread::spawn([&flag, &payload]() {
        payload = 42;
        flag.store(1, MemoryOrder::Release);
    });

    auto consumer = Thread::spawn([&flag, &payload]() -> int {
        while (flag.load(MemoryOrder::Acquire) == 0) {}
        return payload;
    });

    producer.join();
    auto result = consumer.join();
    ASSERT_TRUE(result.is_some());
    ASSERT_EQ(result.get_unsafe(), 42);
}

TEST_CASE(atomic_spinlock_from_atomic_bool)
{
    Atomic<bool> lock(false);
    int shared_counter = 0;
    constexpr int ITERS = 50000;

    auto worker = [&lock, &shared_counter]() {
        for (int i = 0; i < ITERS; i++) {
            bool expected = false;
            while (!lock.compare_exchange_weak(
                expected, /*desired=*/true, MemoryOrder::Acquire, MemoryOrder::Relaxed
            )) {
                expected = false;
            }
            shared_counter++;
            lock.store(/*desired=*/false, MemoryOrder::Release);
        }
    };

    auto h1 = Thread::spawn([&worker]() { worker(); });
    auto h2 = Thread::spawn([&worker]() { worker(); });
    auto h3 = Thread::spawn([&worker]() { worker(); });
    auto h4 = Thread::spawn([&worker]() { worker(); });

    h1.join();
    h2.join();
    h3.join();
    h4.join();

    ASSERT_EQ(shared_counter, 4 * ITERS);
}

// =============================================================================
// 3. Type/Width Coverage
// =============================================================================

TEST_CASE(atomic_int8_roundtrip)
{
    Atomic<int8_t> a(static_cast<int8_t>(-128));
    ASSERT_EQ(a.load(), static_cast<int8_t>(-128));
    a.store(127);
    ASSERT_EQ(a.load(), static_cast<int8_t>(127));
}

TEST_CASE(atomic_int16_roundtrip)
{
    Atomic<int16_t> a(static_cast<int16_t>(-32768));
    ASSERT_EQ(a.load(), static_cast<int16_t>(-32768));
    a.store(32767);
    ASSERT_EQ(a.load(), static_cast<int16_t>(32767));
}

TEST_CASE(atomic_int32_roundtrip)
{
    constexpr int32_t max32 = 0x7FFFFFFF;
    Atomic<int32_t> a(max32);
    ASSERT_EQ(a.load(), max32);
}

// 64-bit atomics are not lock-free on 32-bit targets (e.g. Arm Cortex-M, Xtensa).
#if INTPTR_MAX >= INT64_MAX
TEST_CASE(atomic_int64_roundtrip)
{
    constexpr int64_t max64 = 0x7FFFFFFFFFFFFFFFLL;
    constexpr int64_t min64 = -9223372036854775807LL - 1;
    Atomic<int64_t> a(max64);
    ASSERT_EQ(a.load(), max64);
    a.fetch_add(1);
    ASSERT_EQ(a.load(), min64);
}
#endif

// =============================================================================
// 4. Enum Atomic (state-machine use case)
// =============================================================================

namespace {

enum class State : int
{
    Idle,
    Running,
    Stopped
};

template<typename T, typename = void>
struct has_fetch_add : atl::false_type
{};

template<typename T>
struct has_fetch_add<
    T,
    decltype(static_cast<void>(static_cast<Atomic<T>*>(nullptr)->fetch_add(T{})))> : atl::true_type
{};

} // anonymous namespace

TEST_CASE(atomic_enum_load_store)
{
    Atomic<State> s(State::Idle);
    ASSERT_EQ(static_cast<int>(s.load()), static_cast<int>(State::Idle));

    s.store(State::Running);
    ASSERT_EQ(static_cast<int>(s.load()), static_cast<int>(State::Running));
}

TEST_CASE(atomic_enum_exchange)
{
    Atomic<State> s(State::Idle);
    State old = s.exchange(State::Running);
    ASSERT_EQ(static_cast<int>(old), static_cast<int>(State::Idle));
    ASSERT_EQ(static_cast<int>(s.load()), static_cast<int>(State::Running));
}

TEST_CASE(atomic_enum_cas_success)
{
    Atomic<State> s(State::Idle);
    State expected = State::Idle;
    bool ok = s.compare_exchange_strong(expected, State::Running);
    ASSERT_TRUE(ok);
    ASSERT_EQ(static_cast<int>(s.load()), static_cast<int>(State::Running));
}

TEST_CASE(atomic_enum_cas_failure_reports_actual)
{
    Atomic<State> s(State::Running);
    State expected = State::Idle;
    bool ok = s.compare_exchange_strong(expected, State::Stopped);
    ASSERT_FALSE(ok);
    ASSERT_EQ(static_cast<int>(expected), static_cast<int>(State::Running));
}

TEST_CASE(atomic_enum_no_fetch_add)
{
    static_assert(!has_fetch_add<State>::value, "fetch_add must not be available for enum types");
    static_assert(!has_fetch_add<bool>::value, "fetch_add must not be available for bool");
}

// =============================================================================
// 5. Thread Fence
// =============================================================================

TEST_CASE(atomic_thread_fence_compiles)
{
    atomic_thread_fence(MemoryOrder::Acquire);
    atomic_thread_fence(MemoryOrder::Release);
    atomic_thread_fence(MemoryOrder::AcqRel);
    atomic_thread_fence(MemoryOrder::SeqCst);
}
