/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>

#include "atl/fwassert.hpp"
#include "atl/option.hpp"
#include "atl/queue.hpp"
#include "atl/utility.hpp"
#include "core/mutex.hpp"

/**
 * @file mpsc_queue.hpp
 * @brief Unbounded multi-producer, single-consumer queue
 *
 * @code
 * MpscQueue<Request> m_requests;
 * m_requests.push(Request{...});              // any thread
 * m_requests.drain([](Request&& r) { ... });  // owning thread only
 * @endcode
 */
namespace ADI::dxrt {

template<typename T>
class MpscQueue
{
public:
    MpscQueue() = default;

    MpscQueue(const MpscQueue&) = delete;
    MpscQueue& operator=(const MpscQueue&) = delete;
    MpscQueue(MpscQueue&&) = delete;
    MpscQueue& operator=(MpscQueue&&) = delete;

    ~MpscQueue() = default;

    /**
     * @brief Queue a value for the consumer (never fails)
     * @return Number of queued values, including this one
     */
    // NOLINTNEXTLINE(modernize-use-nodiscard): most callers only need the push
    size_t push(T value) const
    {
        auto queue = m_queue.lock();
        queue->push(atl::move(value));
        return queue->size();
    }

    /**
     * @brief Take the oldest queued value, if any (owning thread)
     */
    atl::Option<T> try_pop() { return m_queue.lock()->pop(); }

    /**
     * @brief Deliver every value queued before the call, oldest first (owning thread)
     *
     * @p fn runs without the lock held, so it may push() on this queue; values
     * pushed while draining wait for the next drain(). Not re-entrant.
     *
     * @return Number of values delivered
     */
    template<typename F>
    size_t drain(F&& fn)
    {
        assert(m_batch.empty() && "MpscQueue::drain is not re-entrant");
        // Swap rather than move out, so both queues keep their spare block.
        atl::swap(*m_queue.lock(), m_batch);

        size_t delivered = 0;
        while (auto value = m_batch.pop()) {
            fn(atl::move(value.get_unsafe()));
            ++delivered;
        }
        return delivered;
    }

private:
    mutable Mutex<atl::Queue<T>> m_queue;
    atl::Queue<T> m_batch; // drain() scratch; empty between calls
};

} // namespace ADI::dxrt
