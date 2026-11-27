/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>

#include "atl/function.hpp"

namespace ADI::dxrt {

/**
 * @brief Tells an executor that one of its tasks has work
 *
 * Owned by the executor; valid until the task is stopped.
 */
class TaskNotifier
{
public:
    TaskNotifier() = default;
    TaskNotifier(const TaskNotifier&) = delete;
    TaskNotifier(TaskNotifier&&) = delete;
    TaskNotifier& operator=(const TaskNotifier&) = delete;
    TaskNotifier& operator=(TaskNotifier&&) = delete;

    /// Poll the task soon; calls between two polls coalesce into one
    virtual void notify() const = 0;

protected:
    ~TaskNotifier() = default;
};

/**
 * @brief Abstract interface for execution strategies
 */
class TaskExecutor
{
public:
    using TaskId = size_t;

    static constexpr TaskId INVALID_TASK = 0;

    struct Task
    {
        TaskId id = INVALID_TASK;
        /// nullptr where the executor polls every task anyway
        const TaskNotifier* notifier = nullptr;
    };

    TaskExecutor() = default;
    TaskExecutor(const TaskExecutor&) = delete;
    TaskExecutor(TaskExecutor&&) = delete;
    TaskExecutor& operator=(const TaskExecutor&) = delete;
    TaskExecutor& operator=(TaskExecutor&&) = delete;
    virtual ~TaskExecutor() = default;

    /**
     * @brief Submit a polling function, called repeatedly until stop()
     *
     * @param poll_fn Function polled once per round
     * @return The task's id, to pass to stop(), and its notifier
     */
    [[nodiscard]] virtual Task submit(atl::Function<void()> poll_fn) = 0;

    /**
     * @brief Stop a task
     *
     * Once this returns, the task's poll_fn is not running and never runs
     * again, and its notifier is gone. Not from inside a task. Unknown ids
     * are ignored.
     */
    virtual void stop(TaskId task_id) = 0;

    /**
     * @brief Run pending tasks (for cooperative executors)
     *
     * Default implementation does nothing.
     */
    virtual void run_pending() {}
};

} // namespace ADI::dxrt
