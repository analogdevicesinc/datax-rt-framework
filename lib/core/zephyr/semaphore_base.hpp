/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <zephyr/kernel.h>

namespace ADI::dxrt::detail {

class SemaphoreBase
{
public:
    SemaphoreBase(const SemaphoreBase&) = delete;
    SemaphoreBase& operator=(const SemaphoreBase&) = delete;
    SemaphoreBase(SemaphoreBase&&) = delete;
    SemaphoreBase& operator=(SemaphoreBase&&) = delete;

protected:
    explicit SemaphoreBase(uint32_t initial = 0) { k_sem_init(&m_sem, initial, K_SEM_MAX_LIMIT); }

    ~SemaphoreBase() = default;

    void give_impl() { k_sem_give(&m_sem); }

    bool take_impl(uint32_t timeout_ms)
    {
        k_timeout_t t = (timeout_ms == UINT32_MAX) ? K_FOREVER : K_MSEC(timeout_ms);
        return k_sem_take(&m_sem, t) == 0;
    }

    bool take_us_impl(uint32_t timeout_us) { return k_sem_take(&m_sem, K_USEC(timeout_us)) == 0; }

private:
    struct k_sem m_sem;
};

} // namespace ADI::dxrt::detail