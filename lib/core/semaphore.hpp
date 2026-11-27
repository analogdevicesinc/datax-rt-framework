/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#if defined(DXRT_PLATFORM_ZEPHYR)
#    include "core/zephyr/semaphore_base.hpp"
#elif defined(DXRT_PLATFORM_POSIX)
#    include "core/posix/semaphore_base.hpp"
#elif defined(DXRT_PLATFORM_NOOS) && __has_include(<no_os_semaphore.h>)
#    include "core/noos/semaphore_base.hpp"
#else
#    warning "Unknown platform: using no-op semaphore implementation"
#    include "core/semaphore_base.hpp"
#endif

namespace ADI::dxrt {

class Semaphore : private detail::SemaphoreBase
{
public:
    explicit Semaphore(uint32_t initial = 0) : detail::SemaphoreBase(initial) {}

    void give() { give_impl(); }

    [[nodiscard]] bool take(uint32_t timeout_ms = UINT32_MAX) { return take_impl(timeout_ms); }

#if defined(DXRT_PLATFORM_ZEPHYR) || defined(DXRT_PLATFORM_POSIX)
    /// Take with a timeout in microseconds (no-OS semaphores can't time out)
    [[nodiscard]] bool take_us(uint32_t timeout_us) { return take_us_impl(timeout_us); }
#endif
};

} // namespace ADI::dxrt