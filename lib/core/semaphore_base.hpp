/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

namespace ADI::dxrt::detail {

// No-op semaphore
class SemaphoreBase
{
public:
    SemaphoreBase(const SemaphoreBase&) = delete;
    SemaphoreBase& operator=(const SemaphoreBase&) = delete;
    SemaphoreBase(SemaphoreBase&&) = delete;
    SemaphoreBase& operator=(SemaphoreBase&&) = delete;

protected:
    explicit SemaphoreBase(uint32_t /*initial*/ = 0) {}

    ~SemaphoreBase() = default;

    void give_impl() {}

    bool take_impl(uint32_t /*timeout_ms*/) { return true; }
};

} // namespace ADI::dxrt::detail