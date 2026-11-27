/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

extern "C" {
#include <no_os_semaphore.h>
}

namespace ADI::dxrt::detail {

class SemaphoreBase
{
public:
    SemaphoreBase(const SemaphoreBase&) = delete;
    SemaphoreBase& operator=(const SemaphoreBase&) = delete;
    SemaphoreBase(SemaphoreBase&&) = delete;
    SemaphoreBase& operator=(SemaphoreBase&&) = delete;

protected:
    explicit SemaphoreBase(uint32_t initial = 0)
    {
        // no-OS creates a binary semaphore; initial count > 1 is ignored
        no_os_semaphore_init(&m_semaphore);
        if (initial == 0) {
            no_os_semaphore_take(m_semaphore);
        }
    }

    ~SemaphoreBase() { no_os_semaphore_remove(m_semaphore); }

    void give_impl() { no_os_semaphore_give(m_semaphore); }

    bool take_impl(uint32_t /*timeout_ms*/)
    {
        // no-OS does not support timeouts; block indefinitely
        no_os_semaphore_take(m_semaphore);
        return true;
    }

private:
    void* m_semaphore{nullptr};
};

} // namespace ADI::dxrt::detail