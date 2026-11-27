/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/atomic.hpp"
#include "core/cooperative_executor.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"
#include "modules/thread_per_task_executor.hpp"

using namespace ADI::dxrt;
using namespace testing;

namespace {

constexpr uint32_t LONG_US = 1000000; // a period no test should wait out

// Wait up to LONG_US / 2 for @p polls to exceed @p count.
bool polled_past(const Atomic<uint32_t>& polls, uint32_t count)
{
    const uint64_t deadline = monotonic_us() + (LONG_US / 2);
    while (monotonic_us() < deadline) {
        if (polls.load() > count) {
            return true;
        }
        Thread::sleep_us(100);
    }
    return false;
}

} // namespace

TEST_CASE(cooperative_executor_polls_until_stopped)
{
    CooperativeExecutor executor;
    uint32_t polls = 0;
    const auto task = executor.submit([&polls]() { ++polls; });
    ASSERT_NULL(task.notifier);

    executor.run_pending();
    executor.run_pending();
    ASSERT_EQ(polls, 2U);

    executor.stop(task.id);
    executor.run_pending();
    ASSERT_EQ(polls, 2U);
    executor.stop(task.id); // unknown ids are ignored
}

TEST_CASE(thread_per_task_polls_after_the_period)
{
    ThreadPerTaskExecutor executor({.poll_interval_us = 100});
    Atomic<uint32_t> polls{0};
    const auto task = executor.submit([&polls]() { polls.fetch_add(1); });
    ASSERT_TRUE(polled_past(polls, 2));
    executor.stop(task.id);
}

TEST_CASE(thread_per_task_notify_polls_before_the_period)
{
    ThreadPerTaskExecutor executor({.poll_interval_us = LONG_US});
    Atomic<uint32_t> polls{0};
    const auto task = executor.submit([&polls]() { polls.fetch_add(1); });
    ASSERT_NOT_NULL(task.notifier);

    ASSERT_TRUE(polled_past(polls, 0));
    const uint32_t before = polls.load();
    task.notifier->notify();
    ASSERT_TRUE(polled_past(polls, before));

    executor.stop(task.id);
}

TEST_CASE(thread_per_task_stop_does_not_wait_out_the_interval)
{
    ThreadPerTaskExecutor executor({.poll_interval_us = LONG_US});
    Atomic<uint32_t> polls{0};
    const auto task = executor.submit([&polls]() { polls.fetch_add(1); });
    ASSERT_TRUE(polled_past(polls, 0));

    const uint64_t start = monotonic_us();
    executor.stop(task.id);
    ASSERT_LT(monotonic_us() - start, static_cast<uint64_t>(LONG_US / 2));

    // Stopped means no poll is running and none follows.
    const uint32_t after_stop = polls.load();
    Thread::sleep_ms(5);
    ASSERT_EQ(polls.load(), after_stop);
}

TEST_CASE(thread_per_task_destructor_stops_tasks)
{
    Atomic<uint32_t> polls{0};
    {
        ThreadPerTaskExecutor executor({.poll_interval_us = 100});
        const auto poll_fn = [&polls]() { polls.fetch_add(1); };
        (void) executor.submit(poll_fn);
        (void) executor.submit(poll_fn);
        ASSERT_TRUE(polled_past(polls, 1));
    }
    const uint32_t after = polls.load();
    Thread::sleep_ms(5);
    ASSERT_EQ(polls.load(), after);
}
