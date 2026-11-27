/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/option.hpp"

extern "C" {
void no_os_mdelay(uint32_t msecs);
void no_os_udelay(uint32_t usecs);
}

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
    ~ThreadBase() = default;

    ThreadBase(ThreadBase&& other) noexcept : m_data(other.m_data) { other.m_data = nullptr; }

    ThreadBase& operator=(ThreadBase&& other) noexcept
    {
        if (this != &other) {
            m_data = other.m_data;
            other.m_data = nullptr;
        }
        return *this;
    }

    bool create_impl(void* data, size_t, const char*, atl::Option<ThreadPriority>)
    {
        m_data = data;
        return true;
    }

    void join_impl()
    {
        if (m_data != nullptr) {
            run_thread(m_data);
            m_data = nullptr;
        }
    }

    [[nodiscard]] bool is_created_impl() const { return m_data != nullptr; }

    static void yield_impl() {}

    static void sleep_ms_impl(uint32_t ms)
    {
        if (ms > 0) {
            no_os_mdelay(ms);
        }
    }

    static void sleep_us_impl(uint32_t us)
    {
        if (us > 0) {
            no_os_udelay(us);
        }
    }

private:
    void* m_data{nullptr};
};

} // namespace ADI::dxrt::detail
