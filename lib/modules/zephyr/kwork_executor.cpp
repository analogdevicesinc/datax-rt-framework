/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/kwork_executor.hpp"

#include "atl/vector.hpp"

namespace ADI::dxrt {

KWorkExecutor::Work::Work(
    atl::Function<void()> poll_fn,
    k_work_q* queue,
    uint32_t poll_interval_us
) :
    m_poll_fn(atl::move(poll_fn)),
    m_queue(queue != nullptr ? queue : &k_sys_work_q),
    m_poll_interval(K_USEC(poll_interval_us))
{
    m_slot.owner = this;
    k_work_init_delayable(&m_slot.work, handler);
}

void KWorkExecutor::Work::start() const
{
    // Nothing else can see this Work yet, so no lock.
    (void) k_work_schedule_for_queue(m_queue, &m_slot.work, K_NO_WAIT);
}

void KWorkExecutor::Work::notify() const
{
    const k_spinlock_key_t key = k_spin_lock(&m_lock);
    if (!m_stopped) {
        (void) k_work_reschedule_for_queue(m_queue, &m_slot.work, K_NO_WAIT);
    }
    k_spin_unlock(&m_lock, key);
}

void KWorkExecutor::Work::stop() const
{
    const k_spinlock_key_t key = k_spin_lock(&m_lock);
    m_stopped = true;
    k_spin_unlock(&m_lock, key);

    k_work_sync sync{};
    (void) k_work_cancel_delayable_sync(&m_slot.work, &sync);
}

void KWorkExecutor::Work::handler(k_work* work)
{
    auto* delayable = k_work_delayable_from_work(work);
    const Work* self = CONTAINER_OF(delayable, Slot, work)->owner;

    self->m_poll_fn();

    const k_spinlock_key_t key = k_spin_lock(&self->m_lock);
    if (!self->m_stopped) {
        (void) k_work_schedule_for_queue(self->m_queue, &self->m_slot.work, self->m_poll_interval);
    }
    k_spin_unlock(&self->m_lock, key);
}

TaskExecutor::Task KWorkExecutor::submit(atl::Function<void()> poll_fn)
{
    auto guard = m_tasks.lock();
    const TaskId task_id = m_next_task_id++;
    const Work& work =
        guard->emplace(task_id, atl::move(poll_fn), m_config.queue, m_config.poll_interval_us)
            .first->second;
    work.start();
    return {.id = task_id, .notifier = &work};
}

void KWorkExecutor::stop(TaskId task_id)
{
    const Work* work = nullptr;
    {
        auto guard = m_tasks.lock();
        auto iter = guard->find(task_id);
        if (iter == guard->end()) {
            return;
        }
        work = &iter->second;
    }
    work->stop();
    m_tasks.lock()->erase(task_id);
}

KWorkExecutor::~KWorkExecutor()
{
    atl::Vector<TaskId> task_ids;
    {
        auto guard = m_tasks.lock();
        for (const auto& [id, work] : *guard) {
            task_ids.push_back(id);
        }
    }
    for (const TaskId task_id : task_ids) {
        stop(task_id);
    }
}

} // namespace ADI::dxrt
