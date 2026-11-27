/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

// Platform-specific mutex base selection
#if defined(DXRT_PLATFORM_ZEPHYR)
#    include "core/zephyr/mutex_base.hpp"
#elif defined(DXRT_PLATFORM_POSIX)
#    include "core/posix/mutex_base.hpp"
#elif defined(DXRT_PLATFORM_NOOS) && __has_include(<no_os_mutex.h>)
#    include "core/noos/mutex_base.hpp"
#else
#    warning "Unknown platform: using no-op mutex implementation"
#    include "core/mutex_base.hpp"
#endif

#include "atl/option.hpp"
#include "atl/utility.hpp"

namespace ADI::dxrt {

// Forward declarations
template<typename T = void>
class Mutex;

template<typename T = void>
class MutexGuard;

// =============================================================================
// MutexGuard<void> - Guard for value-less mutex
// =============================================================================

template<>
class MutexGuard<void>
{
public:
    explicit MutexGuard(const Mutex<void>& mutex) : m_mutex(&mutex) {}

    ~MutexGuard();

    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;

    MutexGuard(MutexGuard&& other) noexcept :
        m_mutex(other.m_mutex),
        m_owns(atl::exchange(other.m_owns, false))
    {
    }

    MutexGuard& operator=(MutexGuard&& other) noexcept;

private:
    const Mutex<void>* m_mutex;
    bool m_owns{true};
};

// =============================================================================
// MutexGuard<T> - Guard with value access
// =============================================================================

template<typename T>
class MutexGuard
{
public:
    explicit MutexGuard(const Mutex<T>& mutex) : m_mutex(&mutex) {}

    ~MutexGuard()
    {
        if (m_owns) {
            m_mutex->unlock_impl();
        }
    }

    MutexGuard(const MutexGuard&) = delete;
    MutexGuard& operator=(const MutexGuard&) = delete;

    MutexGuard(MutexGuard&& other) noexcept :
        m_mutex(other.m_mutex),
        m_owns(atl::exchange(other.m_owns, false))
    {
    }

    MutexGuard& operator=(MutexGuard&& other) noexcept
    {
        if (this != &other) {
            if (m_owns) {
                m_mutex->unlock_impl();
            }
            m_mutex = other.m_mutex;
            m_owns = atl::exchange(other.m_owns, false);
        }
        return *this;
    }

    T& operator*() { return m_mutex->m_value; }

    const T& operator*() const { return m_mutex->m_value; }

    T* operator->() { return &m_mutex->m_value; }

    const T* operator->() const { return &m_mutex->m_value; }

private:
    const Mutex<T>* m_mutex;
    bool m_owns{true};
};

// =============================================================================
// Mutex<void> - Value-less mutex (pure synchronization primitive)
// =============================================================================

template<>
class Mutex<void> : private detail::MutexBase
{
    friend class MutexGuard<void>;

public:
    Mutex() = default;

    Mutex(const Mutex&) = delete;
    Mutex& operator=(const Mutex&) = delete;
    Mutex(Mutex&&) = delete;
    Mutex& operator=(Mutex&&) = delete;

    [[nodiscard]] MutexGuard<void> lock() const
    {
        lock_impl();
        return MutexGuard<void>(*this);
    }

    [[nodiscard]] atl::Option<MutexGuard<void>> try_lock() const
    {
        if (try_lock_impl()) {
            return MutexGuard<void>(*this);
        }
        return atl::None;
    }
};

// =============================================================================
// Mutex<T> - Mutex protecting a value
// =============================================================================

template<typename T>
class Mutex : private detail::MutexBase
{
    friend class MutexGuard<T>;

public:
    Mutex() : m_value{} {}

    explicit Mutex(const T& value) : m_value(value) {}

    explicit Mutex(T&& value) : m_value(atl::move(value)) {}

    MutexGuard<T> lock() const
    {
        lock_impl();
        return MutexGuard<T>(*this);
    }

    atl::Option<MutexGuard<T>> try_lock() const
    {
        if (try_lock_impl()) {
            return MutexGuard<T>(*this);
        }
        return atl::None;
    }

private:
    mutable T m_value;
};

// =============================================================================
// MutexGuard<void> out-of-line definitions (required due to circular dependency)
// =============================================================================

inline MutexGuard<void>::~MutexGuard()
{
    if (m_owns) {
        m_mutex->unlock_impl();
    }
}

inline MutexGuard<void>& MutexGuard<void>::operator=(MutexGuard&& other) noexcept
{
    if (this != &other) {
        if (m_owns) {
            m_mutex->unlock_impl();
        }
        m_mutex = other.m_mutex;
        m_owns = atl::exchange(other.m_owns, false);
    }
    return *this;
}

} // namespace ADI::dxrt
