/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <time.h>

// macOS does not implement unnamed POSIX semaphores (sem_init fails) or sem_clockwait.
#if defined(__APPLE__)
#    include <dispatch/dispatch.h>
#else
#    include <semaphore.h>
#endif

namespace ADI::dxrt::detail {

class SemaphoreBase
{
public:
    SemaphoreBase(const SemaphoreBase&) = delete;
    SemaphoreBase& operator=(const SemaphoreBase&) = delete;
    SemaphoreBase(SemaphoreBase&&) = delete;
    SemaphoreBase& operator=(SemaphoreBase&&) = delete;

protected:
#if defined(__APPLE__)
    // libdispatch aborts when a semaphore is destroyed with a lower count than it was created
    // with, so it is created at zero and given its initial count afterwards.
    explicit SemaphoreBase(uint32_t initial = 0) : m_sem(dispatch_semaphore_create(0))
    {
        for (uint32_t i = 0; i < initial; ++i) {
            dispatch_semaphore_signal(m_sem);
        }
    }

    ~SemaphoreBase() { dispatch_release(m_sem); }

    void give_impl() { dispatch_semaphore_signal(m_sem); }

    bool take_impl(uint32_t timeout_ms)
    {
        dispatch_time_t deadline = DISPATCH_TIME_FOREVER;
        if (timeout_ms == 0) {
            deadline = DISPATCH_TIME_NOW;
        } else if (timeout_ms != UINT32_MAX) {
            deadline = dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(timeout_ms) * 1000000);
        }
        return dispatch_semaphore_wait(m_sem, deadline) == 0;
    }

    bool take_us_impl(uint32_t timeout_us)
    {
        dispatch_time_t deadline = DISPATCH_TIME_NOW;
        if (timeout_us != 0) {
            deadline = dispatch_time(DISPATCH_TIME_NOW, static_cast<int64_t>(timeout_us) * 1000);
        }
        return dispatch_semaphore_wait(m_sem, deadline) == 0;
    }

private:
    dispatch_semaphore_t m_sem;
};
#else
    explicit SemaphoreBase(uint32_t initial = 0) { sem_init(&m_sem, 0, initial); }

    ~SemaphoreBase() { sem_destroy(&m_sem); }

    void give_impl() { sem_post(&m_sem); }

    bool take_impl(uint32_t timeout_ms)
    {
        if (timeout_ms == UINT32_MAX) {
            return sem_wait(&m_sem) == 0;
        }

        if (timeout_ms == 0) {
            return sem_trywait(&m_sem) == 0;
        }

        return wait_us(uint64_t{timeout_ms} * 1000U);
    }

    bool take_us_impl(uint32_t timeout_us) { return wait_us(timeout_us); }

private:
#    ifdef __GLIBC__
    static constexpr clockid_t WAIT_CLOCK = CLOCK_MONOTONIC;

    int wait_until(const timespec* ts) { return sem_clockwait(&m_sem, WAIT_CLOCK, ts); }
#    else
    // sem_clockwait() is glibc-only; sem_timedwait() (musl) takes a CLOCK_REALTIME deadline
    static constexpr clockid_t WAIT_CLOCK = CLOCK_REALTIME;

    int wait_until(const timespec* ts) { return sem_timedwait(&m_sem, ts); }
#    endif

    bool wait_us(uint64_t timeout_us)
    {
        struct timespec ts;
        if (clock_gettime(WAIT_CLOCK, &ts) == -1) {
            return false;
        }
        ts.tv_sec += static_cast<time_t>(timeout_us / 1000000U);
        ts.tv_nsec += static_cast<long>(timeout_us % 1000000U) * 1000L;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000L;
        }
        return wait_until(&ts) == 0;
    }

    sem_t m_sem;
};
#endif

} // namespace ADI::dxrt::detail