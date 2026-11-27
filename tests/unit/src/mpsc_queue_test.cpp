/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/mpsc_queue.hpp"

#include "atl/memory.hpp"
#include "atl/vector.hpp"
#include "core/atomic.hpp"
#include "core/thread.hpp"
#include "framework/test_entry.hpp"

using namespace ADI::dxrt;
using namespace testing;

namespace {

// The simulated SoC is far slower than a host; keep the threaded tests short there.
#ifdef __ZEPHYR__
constexpr int PRODUCERS = 3;
constexpr int PER_PRODUCER = 200;
#else
constexpr int PRODUCERS = 4;
constexpr int PER_PRODUCER = 5000;
#endif

// Encodes (producer, sequence) so the consumer can check per-producer order.
uint32_t encode(int producer, int seq)
{
    return (static_cast<uint32_t>(producer) << 24U) | static_cast<uint32_t>(seq);
}

int producer_of(uint32_t v)
{
    return static_cast<int>(v >> 24U);
}

int seq_of(uint32_t v)
{
    return static_cast<int>(v & 0xFFFFFFU);
}

} // namespace

// =============================================================================
// Single-threaded semantics
// =============================================================================

TEST_CASE(mpsc_try_pop_empty_is_none)
{
    MpscQueue<int> queue;
    ASSERT_TRUE(queue.try_pop().is_none());
}

TEST_CASE(mpsc_fifo_order)
{
    MpscQueue<int> queue;
    for (int i = 0; i < 5; ++i) {
        queue.push(i);
    }
    for (int i = 0; i < 5; ++i) {
        auto v = queue.try_pop();
        ASSERT_TRUE(v.is_some());
        ASSERT_EQ(v.get_unsafe(), i);
    }
    ASSERT_TRUE(queue.try_pop().is_none());
}

TEST_CASE(mpsc_drain_delivers_in_order)
{
    MpscQueue<int> queue;
    for (int i = 0; i < 5; ++i) {
        queue.push(i);
    }
    int expected = 0;
    const size_t n = queue.drain([&](int&& v) {
        ASSERT_EQ(v, expected);
        ++expected;
    });
    ASSERT_EQ(n, 5U);
    const size_t again = queue.drain([](int&&) { ASSERT_TRUE(false); });
    ASSERT_EQ(again, 0U);
}

TEST_CASE(mpsc_drain_defers_values_pushed_while_draining)
{
    MpscQueue<int> queue;
    queue.push(1);
    queue.push(2);

    atl::Vector<int> seen;
    const size_t first = queue.drain([&](int&& v) {
        seen.push_back(v);
        queue.push(v + 10); // re-entrant push: must wait for the next drain
    });
    ASSERT_EQ(first, 2U);
    ASSERT_EQ(seen.size(), 2U);

    seen.clear();
    const size_t second = queue.drain([&](int&& v) { seen.push_back(v); });
    ASSERT_EQ(second, 2U);
    ASSERT_EQ(seen[0], 11);
    ASSERT_EQ(seen[1], 12);
}

TEST_CASE(mpsc_backlog_spans_several_blocks)
{
    MpscQueue<int> queue;
    // Several rounds well past one 16-slot block: growth, then reuse.
    for (int round = 0; round < 3; ++round) {
        for (int i = 0; i < 50; ++i) {
            queue.push(round * 100 + i);
        }
        int expected = round * 100;
        const size_t n = queue.drain([&](int&& v) { ASSERT_EQ(v, expected++); });
        ASSERT_EQ(n, 50U);
    }
    // Interleaved push/pop across block boundaries
    int next_push = 0;
    int next_pop = 0;
    for (int i = 0; i < 100; ++i) {
        queue.push(next_push++);
        queue.push(next_push++);
        auto v = queue.try_pop();
        ASSERT_TRUE(v.is_some());
        ASSERT_EQ(v.get_unsafe(), next_pop++);
    }
    const size_t rest = queue.drain([&](int&& v) { ASSERT_EQ(v, next_pop++); });
    ASSERT_EQ(rest, 100U);
}

TEST_CASE(mpsc_push_returns_backlog)
{
    MpscQueue<int> queue;
    ASSERT_EQ(queue.push(1), 1U);
    ASSERT_EQ(queue.push(2), 2U);
    ASSERT_EQ(queue.push(3), 3U);
    queue.drain([](int&&) {});
    ASSERT_EQ(queue.push(4), 1U);
}

TEST_CASE(mpsc_move_only_values)
{
    MpscQueue<atl::UniquePtr<int>> queue;
    queue.push(atl::make_unique<int>(7));
    queue.push(atl::make_unique<int>(8));

    auto first = queue.try_pop();
    ASSERT_TRUE(first.is_some());
    ASSERT_EQ(*first.get_unsafe(), 7);

    int sum = 0;
    queue.drain([&](atl::UniquePtr<int>&& p) { sum += *p; });
    ASSERT_EQ(sum, 8);
}

TEST_CASE(mpsc_queued_values_destroyed_with_queue)
{
    reset_counters();
    {
        MpscQueue<Tracked> queue;
        for (int i = 0; i < 40; ++i) {
            queue.push(Tracked(i));
        }
    }
    ASSERT_EQ(construction_count(), destruction_count());
}

// =============================================================================
// Concurrency
// =============================================================================

TEST_CASE(mpsc_many_producers_one_consumer)
{
    MpscQueue<uint32_t> queue;
    Atomic<int> ready{0};

    atl::Vector<JoinHandle<void>> producers;
    for (int p = 0; p < PRODUCERS; ++p) {
        producers.push_back(Thread::spawn([p, &queue, &ready]() {
            ready.fetch_add(1);
            for (int i = 0; i < PER_PRODUCER; ++i) {
                queue.push(encode(p, i));
            }
        }));
    }

    // Consume concurrently with the producers.
    atl::Vector<int> next_seq;
    for (int p = 0; p < PRODUCERS; ++p) {
        next_seq.push_back(0);
    }
    int received = 0;
    const int total = PRODUCERS * PER_PRODUCER;
    while (received < total) {
        const size_t n = queue.drain([&](uint32_t&& v) {
            const int p = producer_of(v);
            ASSERT_LT(p, PRODUCERS);
            ASSERT_EQ(seq_of(v), next_seq[static_cast<size_t>(p)]); // FIFO per producer
            ++next_seq[static_cast<size_t>(p)];
        });
        received += static_cast<int>(n);
        if (n == 0) {
            Thread::yield();
        }
    }

    for (auto& h : producers) {
        h.join();
    }
    ASSERT_EQ(received, total);
    ASSERT_TRUE(queue.try_pop().is_none());
    ASSERT_EQ(ready.load(), PRODUCERS);
}
