/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

namespace ADI::dxrt::detail {

/**
 * @brief No-op mutex implementation for single-threaded or unsupported platforms.
 *
 * This class provides empty mutex operations for platforms without threading
 * support or where synchronization is not required.
 */
class MutexBase
{
public:
    MutexBase(const MutexBase&) = delete;
    MutexBase& operator=(const MutexBase&) = delete;
    MutexBase(MutexBase&&) = delete;
    MutexBase& operator=(MutexBase&&) = delete;

protected:
    MutexBase() = default;
    ~MutexBase() = default;

    void lock_impl() const {}

    [[nodiscard]] bool try_lock_impl() const { return true; }

    void unlock_impl() const {}
};

} // namespace ADI::dxrt::detail
