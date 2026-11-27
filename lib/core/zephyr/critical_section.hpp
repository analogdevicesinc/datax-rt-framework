/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/kernel.h>

namespace ADI::dxrt::detail {

// RAII interrupt-masked critical section for uniprocessor targets whose atomic
// RMW builtins are not preemption-safe (e.g. Xtensa cores without S32C1I).
// Masks interrupts for the guard's lifetime, mirroring Zephyr's
// ATOMIC_OPERATIONS_C fallback.
class CriticalSection
{
public:
    CriticalSection() : m_key(irq_lock()) {}

    ~CriticalSection() { irq_unlock(m_key); }

    CriticalSection(const CriticalSection&) = delete;
    CriticalSection& operator=(const CriticalSection&) = delete;
    CriticalSection(CriticalSection&&) = delete;
    CriticalSection& operator=(CriticalSection&&) = delete;

private:
    static_assert(!IS_ENABLED(CONFIG_SMP), "irq_lock critical section is UP-only");

    unsigned int m_key;
};

} // namespace ADI::dxrt::detail
