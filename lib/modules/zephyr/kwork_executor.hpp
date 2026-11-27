/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/kernel.h>

#include "atl/function.hpp"
#include "atl/map.hpp"
#include "core/mutex.hpp"
#include "core/task_executor.hpp"

namespace ADI::dxrt {

/**
 * @brief Executor running each task as a delayable work item on a workqueue
 *
 * A task is polled when notified, or at the latest poll_interval_us after its
 * last poll. All tasks share the workqueue's thread, so no per-task stacks; a
 * poll that blocks holds up every other item on that queue, so prefer a
 * dedicated queue over the system one. Zephyr only.
 */
class KWorkExecutor final : public TaskExecutor
{
public:
    struct Config
    {
        /// Workqueue the tasks run on, started by the caller (nullptr = system workqueue)
        k_work_q* queue = nullptr;
        /// Longest wait between two polls of a task (microseconds, rounded up to a tick)
        uint32_t poll_interval_us = 1000;
    };

    KWorkExecutor() = default;

    explicit KWorkExecutor(Config config) : m_config(config) {}

    ~KWorkExecutor() override;

    [[nodiscard]] Task submit(atl::Function<void()> poll_fn) override;

    void stop(TaskId task_id) override;

private:
    class Work final : public TaskNotifier
    {
    public:
        Work(atl::Function<void()> poll_fn, k_work_q* queue, uint32_t poll_interval_us);

        void notify() const override;

        void start() const;

        /// Once this returns, poll_fn is not running and is never queued again
        void stop() const;

    private:
        // Standard layout, so the handler can find it from its k_work.
        struct Slot
        {
            k_work_delayable work;
            const Work* owner;
        };

        static void handler(k_work* work);

        atl::Function<void()> m_poll_fn;
        k_work_q* m_queue;
        k_timeout_t m_poll_interval;
        mutable Slot m_slot{};
        // Guards m_stopped, and is held while re-arming m_slot.work, so nothing
        // arms it once stop() has set m_stopped.
        mutable k_spinlock m_lock{};
        mutable bool m_stopped = false;
    };

    Config m_config{};
    TaskId m_next_task_id = 1;
    // Map entries don't move, so the queued k_work stays valid until erased.
    Mutex<atl::Map<TaskId, Work>> m_tasks;
};

} // namespace ADI::dxrt
