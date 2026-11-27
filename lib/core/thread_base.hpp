/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/option.hpp"

namespace ADI::dxrt {
enum class ThreadPriority : uint8_t;
class Thread;
} // namespace ADI::dxrt

namespace ADI::dxrt::detail {

void run_thread(void* arg);

/**
 * @brief No-op thread implementation for bare-metal platforms.
 *
 * This class provides sequential execution for platforms without
 * threading support. The "thread" function is executed synchronously
 * when join() is called. Sleep operations are no-ops.
 */
class ThreadBase
{
    /// @cond
    friend class ::ADI::dxrt::Thread;
    /// @endcond

protected:
    ThreadBase() = default;
    ~ThreadBase() = default;

    ThreadBase(const ThreadBase&) = delete;
    ThreadBase& operator=(const ThreadBase&) = delete;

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

    bool is_created_impl() const { return m_data != nullptr; }

    static void yield_impl() {}

    static void sleep_ms_impl(uint32_t) {}

    static void sleep_us_impl(uint32_t) {}

private:
    void* m_data{nullptr};
};

} // namespace ADI::dxrt::detail
