/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/kernel.h>

namespace ADI::dxrt::detail {

class MutexBase
{
public:
    MutexBase(const MutexBase&) = delete;
    MutexBase& operator=(const MutexBase&) = delete;
    MutexBase(MutexBase&&) = delete;
    MutexBase& operator=(MutexBase&&) = delete;

protected:
    constexpr MutexBase() : m_mutex(Z_MUTEX_INITIALIZER(m_mutex)) {}

    ~MutexBase() = default;

    void lock_impl() const { k_mutex_lock(&m_mutex, K_FOREVER); }

    bool try_lock_impl() const { return k_mutex_lock(&m_mutex, K_NO_WAIT) == 0; }

    void unlock_impl() const { k_mutex_unlock(&m_mutex); }

private:
    mutable k_mutex m_mutex;
};

} // namespace ADI::dxrt::detail
