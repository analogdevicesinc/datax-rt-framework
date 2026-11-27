/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <pthread.h>
#include <sched.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "atl/fwassert.hpp"
#include "atl/option.hpp"
#include "atl/utility.hpp"

namespace ADI::dxrt {
enum class ThreadPriority : uint8_t;
class Thread;
} // namespace ADI::dxrt

namespace ADI::dxrt::detail {

void run_thread(void* arg);

class ThreadBase
{
    friend class ::ADI::dxrt::Thread;

public:
    ThreadBase(const ThreadBase&) = delete;
    ThreadBase& operator=(const ThreadBase&) = delete;

protected:
    ThreadBase() = default;

    ~ThreadBase()
    {
        assert(!m_created); // Must join before destruction
    }

    ThreadBase(ThreadBase&& other) noexcept :
        m_thread(other.m_thread),
        m_created(atl::exchange(other.m_created, false))
    {
    }

    ThreadBase& operator=(ThreadBase&& other) noexcept
    {
        if (this != &other) {
            assert(!m_created); // Must join before reassignment
            m_thread = other.m_thread;
            m_created = atl::exchange(other.m_created, false);
        }
        return *this;
    }

    bool create_impl(
        void* data,
        size_t stack_size,
        const char* name,
        atl::Option<ThreadPriority> priority
    )
    {
        if (m_created) {
            return false;
        }

        pthread_attr_t attr;
        pthread_attr_init(&attr);

        if (stack_size > 0) {
            pthread_attr_setstacksize(&attr, stack_size);
        }

        // macOS schedules by QoS class: SCHED_OTHER priorities of 1-99 are outside its range.
#if !defined(__APPLE__)
        if (priority.is_some()) {
            // POSIX: 1-99 range (higher = more priority)
            // Note: SCHED_OTHER ignores these; SCHED_FIFO/RR uses them
            int prio_value = 50;
            switch (priority.get_unsafe()) {
                case ThreadPriority::Low: prio_value = 1; break;
                case ThreadPriority::Normal: prio_value = 50; break;
                case ThreadPriority::High: prio_value = 75; break;
                case ThreadPriority::Realtime: prio_value = 99; break;
            }

            struct sched_param param;
            param.sched_priority = prio_value;
            pthread_attr_setschedparam(&attr, &param);
            pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
        }
#else
        static_cast<void>(priority);
#endif

        int result = pthread_create(&m_thread, &attr, posix_entry, data);
        pthread_attr_destroy(&attr);

        if (result == 0) {
            m_created = true;
#if defined(__linux__)
            if (name != nullptr) {
                pthread_setname_np(m_thread, name);
            }
#endif
            return true;
        }
        return false;
    }

    void join_impl()
    {
        if (!m_created) {
            return;
        }
        pthread_join(m_thread, nullptr);
        m_created = false;
    }

    [[nodiscard]] bool is_created_impl() const { return m_created; }

    static void yield_impl() { sched_yield(); }

    static void sleep_ms_impl(uint32_t ms) { usleep(ms * 1000); }

    static void sleep_us_impl(uint32_t us) { usleep(us); }

private:
    static void* posix_entry(void* arg)
    {
        run_thread(arg);
        return arg;
    }

    pthread_t m_thread{};
    bool m_created{false};
};

} // namespace ADI::dxrt::detail
