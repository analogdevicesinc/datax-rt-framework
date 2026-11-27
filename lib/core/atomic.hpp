/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/type_traits.hpp"

// On Xtensa cores without the single-instruction S32C1I CAS, the __atomic_*
// builtins lower to the l32ex/s32ex exclusive-monitor sequence, which is not
// preemption-safe on the (uniprocessor) Zephyr port. Route RMW operations
// through an interrupt-masked critical section instead.
#if defined(__XTENSA__) || defined(__xtensa__)
#    include <xtensa/config/core-isa.h>
#    if !XCHAL_HAVE_S32C1I
#        define DXRT_ATOMIC_NEEDS_LOCK 1
#    endif
#endif
#ifndef DXRT_ATOMIC_NEEDS_LOCK
#    define DXRT_ATOMIC_NEEDS_LOCK 0
#endif
#if DXRT_ATOMIC_NEEDS_LOCK
#    include "core/zephyr/critical_section.hpp"
#endif

namespace ADI::dxrt {

enum class MemoryOrder : int
{
    Relaxed = __ATOMIC_RELAXED,
    Acquire = __ATOMIC_ACQUIRE,
    Release = __ATOMIC_RELEASE,
    AcqRel = __ATOMIC_ACQ_REL,
    SeqCst = __ATOMIC_SEQ_CST
};

template<typename T>
inline constexpr bool atomic_is_always_lock_free = __atomic_always_lock_free(sizeof(T), nullptr);

namespace detail {

    template<unsigned N>
    struct atomic_storage;

    template<>
    struct atomic_storage<1>
    {
        using type = uint8_t;
    };

    template<>
    struct atomic_storage<2>
    {
        using type = uint16_t;
    };

    template<>
    struct atomic_storage<4>
    {
        using type = uint32_t;
    };

    template<>
    struct atomic_storage<8>
    {
        using type = uint64_t;
    };

    template<typename T>
    using atomic_storage_t = typename atomic_storage<sizeof(T)>::type;

    // On Xtensa, all atomic operations (CAS, fetch_*) require 32-bit operands.
    // Widen sub-word types to uint32_t so native S32C1I works directly.
#if defined(__XTENSA__) || defined(__xtensa__)
    template<typename T>
    using platform_storage_t = atl::conditional_t<(sizeof(T) < 4), uint32_t, atomic_storage_t<T>>;
#else
    template<typename T>
    using platform_storage_t = atomic_storage_t<T>;
#endif

} // namespace detail

template<typename T>
class Atomic
{
    static_assert(atl::is_trivially_copyable_v<T>, "Atomic<T> requires T to be trivially copyable");

    using Storage = detail::platform_storage_t<T>;
    static constexpr bool is_widened = sizeof(Storage) > sizeof(T);
    static constexpr bool needs_lock = DXRT_ATOMIC_NEEDS_LOCK;

    static_assert(
        __atomic_always_lock_free(sizeof(Storage), nullptr),
        "Atomic<T> requires T to be lock-free on this platform"
    );

    __attribute__((always_inline)) static constexpr Storage to_storage(T v) noexcept
    {
        if constexpr (is_widened) {
            Storage s = 0;
            __builtin_memcpy(&s, &v, sizeof(T));
            return s;
        } else {
            return __builtin_bit_cast(Storage, v);
        }
    }

    __attribute__((always_inline)) static constexpr T from_storage(Storage s) noexcept
    {
        if constexpr (is_widened) {
            T v{};
            __builtin_memcpy(&v, &s, sizeof(T));
            return v;
        } else {
            return __builtin_bit_cast(T, s);
        }
    }

    template<typename Op>
    __attribute__((always_inline)) T fetch_op(Op op, T arg, MemoryOrder order) const noexcept
    {
        T expected = load(MemoryOrder::Relaxed);
        while (!do_cas(expected, op(expected, arg), /*weak=*/true, order, MemoryOrder::Relaxed)) {}
        return expected;
    }

    bool do_cas(
        T& expected,
        T desired,
        bool weak,
        MemoryOrder success,
        MemoryOrder failure
    ) const noexcept
    {
#if DXRT_ATOMIC_NEEDS_LOCK
        (void) weak;
        (void) success;
        (void) failure; // -Werror: unused under lock
        detail::CriticalSection guard;
        Storage cur = m_storage;
        if (cur == to_storage(expected)) {
            m_storage = to_storage(desired);
            return true;
        }
        expected = from_storage(cur);
        return false;
#else
        Storage exp = to_storage(expected);
        const bool ok = __atomic_compare_exchange_n(
            &m_storage,
            &exp,
            to_storage(desired),
            weak,
            static_cast<int>(success),
            static_cast<int>(failure)
        );
        if (!ok) {
            expected = from_storage(exp);
        }
        return ok;
#endif
    }

public:
    Atomic() = default;

    constexpr Atomic(T desired) : m_storage(to_storage(desired)) {}

    Atomic(const Atomic&) = delete;
    Atomic& operator=(const Atomic&) = delete;
    Atomic(Atomic&&) = delete;
    Atomic& operator=(Atomic&&) = delete;

    void store(T desired, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
    {
        __atomic_store_n(&m_storage, to_storage(desired), static_cast<int>(order));
    }

    T load(MemoryOrder order = MemoryOrder::SeqCst) const noexcept
    {
        return from_storage(__atomic_load_n(&m_storage, static_cast<int>(order)));
    }

    T exchange(T desired, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
    {
#if DXRT_ATOMIC_NEEDS_LOCK
        (void) order;
        detail::CriticalSection guard;
        Storage old = m_storage;
        m_storage = to_storage(desired);
        return from_storage(old);
#else
        return from_storage(
            __atomic_exchange_n(&m_storage, to_storage(desired), static_cast<int>(order))
        );
#endif
    }

    bool compare_exchange_strong(
        T& expected,
        T desired,
        MemoryOrder success = MemoryOrder::SeqCst,
        MemoryOrder failure = MemoryOrder::SeqCst
    ) const noexcept
    {
        return do_cas(expected, desired, /*weak=*/false, success, failure);
    }

    bool compare_exchange_weak(
        T& expected,
        T desired,
        MemoryOrder success = MemoryOrder::SeqCst,
        MemoryOrder failure = MemoryOrder::SeqCst
    ) const noexcept
    {
        return do_cas(expected, desired, /*weak=*/true, success, failure);
    }

    T fetch_add(T arg, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
        requires(atl::is_integral_v<T> && !atl::is_same_v<T, bool>)
    {
        if constexpr (is_widened || needs_lock) {
            return fetch_op([](T a, T b) { return static_cast<T>(a + b); }, arg, order);
        } else {
            return from_storage(
                __atomic_fetch_add(&m_storage, to_storage(arg), static_cast<int>(order))
            );
        }
    }

    T fetch_sub(T arg, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
        requires(atl::is_integral_v<T> && !atl::is_same_v<T, bool>)
    {
        if constexpr (is_widened || needs_lock) {
            return fetch_op([](T a, T b) { return static_cast<T>(a - b); }, arg, order);
        } else {
            return from_storage(
                __atomic_fetch_sub(&m_storage, to_storage(arg), static_cast<int>(order))
            );
        }
    }

    T fetch_and(T arg, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
        requires(atl::is_integral_v<T> && !atl::is_same_v<T, bool>)
    {
        if constexpr (is_widened || needs_lock) {
            return fetch_op([](T a, T b) { return static_cast<T>(a & b); }, arg, order);
        } else {
            return from_storage(
                __atomic_fetch_and(&m_storage, to_storage(arg), static_cast<int>(order))
            );
        }
    }

    T fetch_or(T arg, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
        requires(atl::is_integral_v<T> && !atl::is_same_v<T, bool>)
    {
        if constexpr (is_widened || needs_lock) {
            return fetch_op([](T a, T b) { return static_cast<T>(a | b); }, arg, order);
        } else {
            return from_storage(
                __atomic_fetch_or(&m_storage, to_storage(arg), static_cast<int>(order))
            );
        }
    }

    T fetch_xor(T arg, MemoryOrder order = MemoryOrder::SeqCst) const noexcept
        requires(atl::is_integral_v<T> && !atl::is_same_v<T, bool>)
    {
        if constexpr (is_widened || needs_lock) {
            return fetch_op([](T a, T b) { return static_cast<T>(a ^ b); }, arg, order);
        } else {
            return from_storage(
                __atomic_fetch_xor(&m_storage, to_storage(arg), static_cast<int>(order))
            );
        }
    }

private:
    mutable Storage m_storage{};
};

class AtomicFlag
{
public:
    constexpr AtomicFlag() = default;

    AtomicFlag(const AtomicFlag&) = delete;
    AtomicFlag& operator=(const AtomicFlag&) = delete;
    AtomicFlag(AtomicFlag&&) = delete;
    AtomicFlag& operator=(AtomicFlag&&) = delete;

    bool test_and_set( // NOLINT(modernize-use-nodiscard)
        MemoryOrder order = MemoryOrder::SeqCst
    ) const noexcept
    {
        return m_flag.exchange(/*desired=*/true, order);
    }

    void clear(MemoryOrder order = MemoryOrder::SeqCst) const noexcept
    {
        m_flag.store(/*desired=*/false, order);
    }

    [[nodiscard]] bool test(MemoryOrder order = MemoryOrder::SeqCst) const noexcept
    {
        return m_flag.load(order);
    }

private:
    Atomic<bool> m_flag{false};
};

inline void atomic_thread_fence(MemoryOrder order) noexcept
{
    __atomic_thread_fence(static_cast<int>(order));
}

} // namespace ADI::dxrt
