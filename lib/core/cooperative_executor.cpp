/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "core/cooperative_executor.hpp"

namespace ADI::dxrt {

TaskExecutor::Task CooperativeExecutor::submit(atl::Function<void()> poll_fn)
{
    auto guard = m_tasks.lock();
    TaskId task_id = m_next_task_id++;
    guard->insert(task_id, atl::move(poll_fn));

    return {.id = task_id};
}

void CooperativeExecutor::stop(TaskId task_id)
{
    m_tasks.lock()->erase(task_id);
}

void CooperativeExecutor::run_pending()
{
    auto guard = m_tasks.lock();
    for (auto& [id, poll_fn] : *guard) {
        poll_fn();
    }
}

} // namespace ADI::dxrt
