/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <pthread.h>

namespace ADI::dxrt::detail {

/**
 * @brief Platform-specific mutex implementation for POSIX systems.
 *
 * This class provides the low-level mutex operations using pthread.
 * It serves as a base class for the platform-agnostic Mutex<T> template.
 */
class MutexBase
{
public:
    MutexBase(const MutexBase&) = delete;
    MutexBase& operator=(const MutexBase&) = delete;
    MutexBase(MutexBase&&) = delete;
    MutexBase& operator=(MutexBase&&) = delete;

protected:
    MutexBase() { pthread_mutex_init(&m_mutex, nullptr); }

    ~MutexBase() { pthread_mutex_destroy(&m_mutex); }

    void lock_impl() const { pthread_mutex_lock(&m_mutex); }

    bool try_lock_impl() const { return pthread_mutex_trylock(&m_mutex) == 0; }

    void unlock_impl() const { pthread_mutex_unlock(&m_mutex); }

private:
    mutable pthread_mutex_t m_mutex;
};

} // namespace ADI::dxrt::detail
