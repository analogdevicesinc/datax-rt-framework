/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/map.hpp"
#include "atl/option.hpp"
#include "core/atomic.hpp"
#include "core/mutex.hpp"
#include "core/semaphore.hpp"
#include "core/task_executor.hpp"
#include "core/thread.hpp"

namespace ADI::dxrt {

/**
 * @brief Executor that spawns one thread per submitted task
 *
 * Each submitted poll_fn runs in its own thread, looping until stop().
 * Only on platforms with threads and timed semaphores (POSIX, Zephyr).
 */
class ThreadPerTaskExecutor final : public TaskExecutor
{
public:
    struct Config
    {
        /// Longest wait between two polls of a task (microseconds)
        uint32_t poll_interval_us = 100;
        size_t stack_size = 0; /// Thread stack size (0 = platform default)
        atl::Option<ThreadPriority> priority{}; /// Thread priority (atl::None = platform default)
    };

    ThreadPerTaskExecutor() = default;

    explicit ThreadPerTaskExecutor(Config config) : m_config(config) {}

    ~ThreadPerTaskExecutor() override;

    [[nodiscard]] Task submit(atl::Function<void()> poll_fn) override;

    void stop(TaskId task_id) override;

private:
    class Notifier final : public TaskNotifier
    {
    public:
        void notify() const override;

        /// Block until notify(), or @p timeout_us elapses (the task's thread only)
        void wait(uint32_t timeout_us) const;

    private:
        mutable Semaphore m_semaphore;
        AtomicFlag m_pending;
    };

    struct TaskThread
    {
        Notifier notifier;
        AtomicFlag stop_requested; // read by the task's thread
        atl::Option<JoinHandle<void>> handle;
    };

    Config m_config{};
    TaskId m_next_task_id = 1;
    Mutex<atl::Map<TaskId, TaskThread>> m_tasks;
};

} // namespace ADI::dxrt
