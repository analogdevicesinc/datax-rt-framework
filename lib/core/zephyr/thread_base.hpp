/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <zephyr/kernel.h>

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
    static constexpr size_t DEFAULT_STACK_SIZE = 2048;

    ThreadBase() = default;

    ~ThreadBase()
    {
        assert(!m_created); // Must join before destruction
        if (m_stack != nullptr) {
            k_thread_stack_free(m_stack);
        }
        delete m_thread;
    }

    ThreadBase(ThreadBase&& other) noexcept :
        m_thread(atl::exchange(other.m_thread, nullptr)),
        m_stack(atl::exchange(other.m_stack, nullptr)),
        m_tid(atl::exchange(other.m_tid, nullptr)),
        m_created(atl::exchange(other.m_created, false))
    {
    }

    ThreadBase& operator=(ThreadBase&& other) noexcept
    {
        if (this != &other) {
            assert(!m_created); // Must join before reassignment
            if (m_stack != nullptr) {
                k_thread_stack_free(m_stack);
            }
            delete m_thread;
            m_thread = atl::exchange(other.m_thread, nullptr);
            m_stack = atl::exchange(other.m_stack, nullptr);
            m_tid = atl::exchange(other.m_tid, nullptr);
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
#if defined(CONFIG_DYNAMIC_THREAD) && defined(CONFIG_DYNAMIC_THREAD_ALLOC)
        if (m_created) {
            return false;
        }

        size_t actual_stack_size = (stack_size > 0) ? stack_size : DEFAULT_STACK_SIZE;

        // Zephyr: lower values = higher priority
        // Preemptive: 0-127, Cooperative: -128 to -1
        int prio = 0; // Default: K_PRIO_PREEMPT(0)
        if (priority.is_some()) {
            switch (priority.get_unsafe()) {
                case ThreadPriority::Low: prio = 10; break; // K_PRIO_PREEMPT(10)
                case ThreadPriority::Normal: prio = 5; break; // K_PRIO_PREEMPT(5)
                case ThreadPriority::High: prio = 0; break; // K_PRIO_PREEMPT(0)
                case ThreadPriority::Realtime: prio = -1; break; // K_PRIO_COOP(0)
            }
        }

        m_stack = k_thread_stack_alloc(actual_stack_size, 0);
        if (m_stack == nullptr) {
            return false;
        }

        // Heap-allocate k_thread so it never moves (kernel tracks by address)
        m_thread = new k_thread{};

        m_tid = k_thread_create(
            m_thread,
            m_stack,
            actual_stack_size,
            zephyr_entry,
            data, // p1: pointer to ThreadDataBase
            nullptr, // p2: unused
            nullptr, // p3: unused
            prio,
            0,
            K_NO_WAIT
        );

        if (m_tid == nullptr) {
            k_thread_stack_free(m_stack);
            m_stack = nullptr;
            delete m_thread;
            m_thread = nullptr;
            return false;
        }

        m_created = true;
#    ifdef CONFIG_THREAD_NAME
        if (name != nullptr) {
            k_thread_name_set(m_tid, name);
        }
#    endif
        return true;
#else
        (void) data;
        (void) stack_size;
        (void) name;
        (void) priority;
        assert(false && "Thread::spawn requires CONFIG_DYNAMIC_THREAD=y");
        return false;
#endif
    }

    void join_impl()
    {
        if (!m_created) {
            return;
        }
        k_thread_join(m_tid, K_FOREVER);
        m_created = false;
    }

    [[nodiscard]] bool is_created_impl() const { return m_created; }

    static void yield_impl() { k_yield(); }

    static void sleep_ms_impl(uint32_t ms) { k_msleep(ms); }

    static void sleep_us_impl(uint32_t us) { k_usleep(us); }

private:
    static void zephyr_entry(void* arg, void*, void*) { run_thread(arg); }

    k_thread* m_thread{nullptr};
    k_thread_stack_t* m_stack{nullptr};
    k_tid_t m_tid{nullptr};
    bool m_created{false};
};

} // namespace ADI::dxrt::detail
