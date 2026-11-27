/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/thread_per_task_executor.hpp"

#include "atl/vector.hpp"

namespace ADI::dxrt {

void ThreadPerTaskExecutor::Notifier::notify() const
{
    if (!m_pending.test_and_set(MemoryOrder::AcqRel)) {
        m_semaphore.give();
    }
}

void ThreadPerTaskExecutor::Notifier::wait(uint32_t timeout_us) const
{
    (void) m_semaphore.take_us(timeout_us);
    // Cleared before the next poll: a notify() racing with this either saw
    // `pending` set and its work is picked up by that poll, or gives again
    // and makes the next wait return at once.
    m_pending.clear(MemoryOrder::Release);
}

TaskExecutor::Task ThreadPerTaskExecutor::submit(atl::Function<void()> poll_fn)
{
    const uint32_t interval = m_config.poll_interval_us;

    auto builder = Thread::Builder{};
    if (m_config.stack_size > 0) {
        builder.stack_size(m_config.stack_size);
    }
    if (m_config.priority.is_some()) {
        builder.priority(m_config.priority.get_unsafe());
    }

    auto guard = m_tasks.lock();
    TaskId task_id = m_next_task_id++;
    // Map entries don't move, so the thread can keep pointers into its entry.
    TaskThread& task = guard->emplace(task_id).first->second;
    const Notifier* notifier = &task.notifier;
    const AtomicFlag* stop_requested = &task.stop_requested;

    task.handle = atl::Some(
        builder.spawn([poll_fn = atl::move(poll_fn), interval, notifier, stop_requested]() mutable {
            while (!stop_requested->test(MemoryOrder::Acquire)) {
                poll_fn();
                notifier->wait(interval);
            }
        })
    );

    return {.id = task_id, .notifier = notifier};
}

void ThreadPerTaskExecutor::stop(TaskId task_id)
{
    atl::Option<JoinHandle<void>> handle;
    {
        auto guard = m_tasks.lock();
        auto iter = guard->find(task_id);
        if (iter == guard->end()) {
            return;
        }
        TaskThread& task = iter->second;
        task.stop_requested.test_and_set(MemoryOrder::Release);
        task.notifier.notify(); // don't wait out a poll interval
        handle = atl::move(task.handle);
        task.handle = atl::None;
    }
    // Joined outside the lock; the entry stays until then.
    if (handle.is_some()) {
        handle.get_unsafe().join();
        m_tasks.lock()->erase(task_id);
    }
}

ThreadPerTaskExecutor::~ThreadPerTaskExecutor()
{
    atl::Vector<TaskId> task_ids;
    {
        auto guard = m_tasks.lock();
        for (const auto& [id, task] : *guard) {
            task_ids.push_back(id);
        }
    }
    for (const TaskId task_id : task_ids) {
        stop(task_id);
    }
}

} // namespace ADI::dxrt
