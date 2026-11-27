/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

extern "C" {
#include <no_os_mutex.h>
}

namespace ADI::dxrt::detail {

/**
 * @brief Mutex implementation using ADI no-OS SDK.
 *
 * This class wraps the no-OS mutex API for bare-metal platforms
 * that have the no-OS SDK available. Provides real interrupt protection.
 */
class MutexBase
{
public:
    MutexBase(const MutexBase&) = delete;
    MutexBase& operator=(const MutexBase&) = delete;
    MutexBase(MutexBase&&) = delete;
    MutexBase& operator=(MutexBase&&) = delete;

protected:
    MutexBase() { no_os_mutex_init(&m_mutex); }

    ~MutexBase() { no_os_mutex_remove(m_mutex); }

    void lock_impl() const { no_os_mutex_lock(m_mutex); }

    bool try_lock_impl() const
    {
        // no-OS SDK doesn't provide try_lock, so we just lock
        no_os_mutex_lock(m_mutex);
        return true;
    }

    void unlock_impl() const { no_os_mutex_unlock(m_mutex); }

private:
    mutable void* m_mutex{nullptr};
};

} // namespace ADI::dxrt::detail
