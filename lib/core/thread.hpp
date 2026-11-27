/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/option.hpp"
#include "atl/utility.hpp"
#include "core/mutex.hpp"

namespace ADI::dxrt {

// Platform-independent thread priority levels
enum class ThreadPriority : uint8_t
{
    Low, // Background tasks, lowest priority
    Normal, // Default for most threads
    High, // Time-sensitive work
    Realtime // Highest priority (cooperative on Zephyr, requires privileges on POSIX)
};
} // namespace ADI::dxrt

// Platform selection
#if defined(DXRT_PLATFORM_ZEPHYR)
#    include "core/zephyr/thread_base.hpp"
#elif defined(DXRT_PLATFORM_POSIX)
#    include "core/posix/thread_base.hpp"
#elif defined(DXRT_PLATFORM_NOOS)
#    include "core/noos/thread_base.hpp"
#else
#    warning "Unknown platform: using no-op thread implementation"
#    include "core/thread_base.hpp"
#endif

namespace ADI::dxrt {

// Forward declarations
template<typename T>
class JoinHandle;

class Thread;

// =============================================================================
// Internal: Type-erased thread data storage
// =============================================================================

namespace detail {

    struct ThreadDataBase
    {
        void* result_ptr{nullptr};
        Mutex<bool> finished{false};
        virtual void execute() = 0;
        virtual ~ThreadDataBase() = default;
    };

    template<typename F, typename R>
    struct ThreadData final : ThreadDataBase
    {
        F callable;
        atl::Option<R> result;

        explicit ThreadData(F f) : callable(atl::move(f)) { result_ptr = &result; }

        void execute() override
        {
            if constexpr (atl::is_void_v<R>) {
                callable();
                result.emplace();
            } else {
                result = callable();
            }
        }
    };

} // namespace detail

// =============================================================================
// JoinHandle<T> - Handle for threads returning a value
// =============================================================================

template<typename T>
class JoinHandle : private detail::ThreadBase
{
    friend class ::ADI::dxrt::Thread;

public:
    ~JoinHandle()
    {
        if (m_data != nullptr) {
            join_impl(); // Block until thread completes
            delete m_data;
        }
    }

    JoinHandle(const JoinHandle&) = delete;
    JoinHandle& operator=(const JoinHandle&) = delete;

    JoinHandle(JoinHandle&& other) noexcept :
        detail::ThreadBase(atl::move(other)),
        m_data(atl::exchange(other.m_data, nullptr))
    {
    }

    JoinHandle& operator=(JoinHandle&& other) noexcept
    {
        if (this != &other) {
            if (m_data != nullptr) {
                join_impl();
                delete m_data;
            }
            detail::ThreadBase::operator=(atl::move(other));
            m_data = atl::exchange(other.m_data, nullptr);
        }
        return *this;
    }

    atl::Option<T> join()
    {
        if (m_data == nullptr) {
            return atl::None;
        }
        join_impl();
        auto* result = static_cast<atl::Option<T>*>(m_data->result_ptr);
        atl::Option<T> ret = atl::move(*result);
        delete m_data;
        m_data = nullptr;
        return ret;
    }

    [[nodiscard]] bool is_joinable() const { return m_data != nullptr && is_created_impl(); }

    [[nodiscard]] bool is_finished() const { return m_data != nullptr && *m_data->finished.lock(); }

private:
    explicit JoinHandle(detail::ThreadDataBase* data) : m_data(data) {}

    detail::ThreadDataBase* m_data{nullptr};
};

// =============================================================================
// Thread - Static spawn interface and Builder
// =============================================================================

class Thread
{
public:
    Thread() = delete;

    // Current thread operations
    static void yield() { detail::ThreadBase::yield_impl(); }

    static void sleep_ms(uint32_t ms) { detail::ThreadBase::sleep_ms_impl(ms); }

    static void sleep_us(uint32_t us) { detail::ThreadBase::sleep_us_impl(us); }

    // Main spawn entry point
    template<typename F, typename R = decltype(atl::declval<atl::remove_cvref_t<F>>()())>
    static JoinHandle<R> spawn(F&& callable)
    {
        return spawn_impl<R>(atl::forward<F>(callable), 0, nullptr, atl::None);
    }

    // Builder for configuring thread parameters before spawning
    class Builder
    {
    public:
        Builder() = default;

        Builder& stack_size(size_t size)
        {
            m_stack_size = size;
            return *this;
        }

        Builder& name(const char* thread_name)
        {
            m_name = thread_name;
            return *this;
        }

        Builder& priority(ThreadPriority priority)
        {
            m_priority = priority;
            return *this;
        }

        template<typename F, typename R = decltype(atl::declval<atl::remove_cvref_t<F>>()())>
        JoinHandle<R> spawn(F&& callable)
        {
            return Thread::spawn_impl<R>(
                atl::forward<F>(callable), m_stack_size, m_name, m_priority
            );
        }

    private:
        size_t m_stack_size{0}; // 0 means use platform default
        const char* m_name{nullptr}; // nullptr means no name
        atl::Option<ThreadPriority> m_priority{}; // None means use platform default
    };

private:
    template<typename R, typename F>
    static JoinHandle<R> spawn_impl(
        F&& callable,
        size_t stack_size,
        const char* name,
        atl::Option<ThreadPriority> priority
    )
    {
        using Data = detail::ThreadData<atl::remove_cvref_t<F>, R>;
        auto* data = new Data(atl::forward<F>(callable));

        JoinHandle<R> handle(data);
        [[maybe_unused]] bool ok = handle.create_impl(data, stack_size, name, priority);
        assert(ok && "Thread creation failed");
        return handle;
    }
};

// =============================================================================
// Common thread entry point implementation
// =============================================================================

namespace detail {

    inline void run_thread(void* arg)
    {
        auto* data = static_cast<ThreadDataBase*>(arg);
        data->execute();
        *data->finished.lock() = true;
    }

} // namespace detail

} // namespace ADI::dxrt
