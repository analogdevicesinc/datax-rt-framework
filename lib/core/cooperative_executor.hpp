/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/map.hpp"
#include "core/mutex.hpp"
#include "core/task_executor.hpp"

namespace ADI::dxrt {

/**
 * @brief Cooperative executor for single-threaded environments
 *
 * No threads are spawned. The caller must call run_pending() periodically
 * to drive execution of all submitted tasks. Ideal for:
 * - Bare-metal systems without threading
 * - Testing with deterministic execution
 * - Main-loop integration
 */
class CooperativeExecutor final : public TaskExecutor
{
public:
    // Every task runs on each run_pending(), so there's no notifier.
    [[nodiscard]] Task submit(atl::Function<void()> poll_fn) override;

    void stop(TaskId task_id) override;

    /**
     * @brief Poll all tasks once
     *
     * Must be called periodically by the application's main loop.
     */
    void run_pending() override;

private:
    TaskId m_next_task_id = 1;
    Mutex<atl::Map<TaskId, atl::Function<void()>>> m_tasks;
};

} // namespace ADI::dxrt
