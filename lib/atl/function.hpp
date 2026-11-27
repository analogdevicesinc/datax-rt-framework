/*
 * Copyright (c) 2025-2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "atl/fwassert.hpp"
#include "atl/type_traits.hpp"
#include "atl/utility.hpp"

namespace atl {
namespace detail {

    inline constexpr size_t SBO_SIZE = 32 - sizeof(uintptr_t); // 24 on 64-bit, 28 on 32-bit
    inline constexpr size_t SBO_ALIGN = alignof(atl::max_align_t);

    template<typename R, typename... Args>
    struct FunctionVtable
    {
        R (*invoke)(void*, Args...);
        void (*move)(void* dst, void* src);
        void (*destroy)(void*);
    };

    static_assert(
        alignof(FunctionVtable<void>) >= 2,
        "Vtable must be 2+ byte aligned for tagged pointer"
    );

    template<typename F, typename R, typename... Args>
    struct FunctionOps
    {
        static R invoke(void* storage, Args... args)
        {
            return (*static_cast<F*>(storage))(atl::forward<Args>(args)...);
        }

        static void move(void* dst, void* src) { new (dst) F(atl::move(*static_cast<F*>(src))); }

        static void destroy(void* storage) { static_cast<F*>(storage)->~F(); }

        static constexpr FunctionVtable<R, Args...> vtable = {
            invoke,
            move,
            is_trivially_destructible_v<F> ? nullptr : destroy // Skip destroy for trivial types
        };
    };

} // namespace detail

// Forward declaration
template<typename Signature>
class Function;

// Partial specialization for function signature
template<typename R, typename... Args>
class Function<R(Args...)>
{
    static_assert(detail::SBO_SIZE >= sizeof(void*), "SBO buffer must hold at least a pointer");

    using Vtable = detail::FunctionVtable<R, Args...>;

    alignas(detail::SBO_ALIGN) mutable unsigned char m_storage[detail::SBO_SIZE]{};
    uintptr_t m_vtable_tagged = 0; // bit 0 = heap flag

    static constexpr uintptr_t heap_bit = 1;

    const Vtable* vtable() const
    {
        return reinterpret_cast<const Vtable*>(m_vtable_tagged & ~heap_bit);
    }

    bool is_heap() const { return m_vtable_tagged & heap_bit; }

    void set_vtable(const Vtable* vt, bool heap)
    {
        m_vtable_tagged = reinterpret_cast<uintptr_t>(vt) | (heap ? heap_bit : 0);
    }

    void*& heap_ptr() { return *reinterpret_cast<void**>(m_storage); }

    void* heap_ptr() const { return *reinterpret_cast<void* const*>(m_storage); }

    void* storage_ptr() const { return is_heap() ? heap_ptr() : m_storage; }

    void move_from(Function& other) noexcept
    {
        m_vtable_tagged = other.m_vtable_tagged;
        if (other.m_vtable_tagged) {
            if (is_heap()) {
                heap_ptr() = other.heap_ptr(); // NOLINT(clang-analyzer-core.uninitialized.Assign)
            } else {
                auto* vt = vtable();
                vt->move(m_storage, other.m_storage);
                if (vt->destroy) {
                    vt->destroy(other.m_storage);
                }
            }
            other.m_vtable_tagged = 0;
        }
    }

    void destroy()
    {
        if (m_vtable_tagged) {
            auto* vt = vtable();
            if (vt->destroy) {
                vt->destroy(storage_ptr());
            }
            if (is_heap()) {
                // NOLINTNEXTLINE(clang-analyzer-core.CallAndMessage)
                delete[] static_cast<unsigned char*>(heap_ptr());
            }
            m_vtable_tagged = 0;
        }
    }

public:
    constexpr Function() noexcept = default;

    constexpr Function(nullptr_t) noexcept {}

    template<typename F>
        requires(!is_same_v<decay_t<F>, Function> && is_invocable_r_v<R, decay_t<F>&, Args...>)
    Function(F&& func)
    {
        using DecayedF = decay_t<F>;

        // Reject null function pointers and null member pointers
        if constexpr (is_pointer_v<DecayedF> || is_member_pointer_v<DecayedF>) {
            if (func == nullptr) {
                return;
            }
        }

        if constexpr (
            sizeof(DecayedF) <= detail::SBO_SIZE && alignof(DecayedF) <= detail::SBO_ALIGN
        ) {
            // SBO: store inline
            new (m_storage) DecayedF(atl::forward<F>(func));
            set_vtable(&detail::FunctionOps<DecayedF, R, Args...>::vtable, /*heap=*/false);
        } else {
            // Heap allocation
            auto* mem = new unsigned char[sizeof(DecayedF)];
            new (mem) DecayedF(atl::forward<F>(func));
            heap_ptr() = mem;
            set_vtable(&detail::FunctionOps<DecayedF, R, Args...>::vtable, /*heap=*/true);
        }
    }

    Function(const Function&) = delete;
    Function& operator=(const Function&) = delete;

    Function(Function&& other) noexcept { move_from(other); }

    Function& operator=(Function&& other) noexcept
    {
        if (this != &other) {
            destroy();
            move_from(other);
        }
        return *this;
    }

    Function& operator=(nullptr_t) noexcept
    {
        destroy();
        return *this;
    }

    ~Function() { destroy(); }

    explicit operator bool() const noexcept { return m_vtable_tagged != 0; }

    bool operator==(nullptr_t) const noexcept { return m_vtable_tagged == 0; }

    R operator()(Args... args) const
    {
        assert(m_vtable_tagged);
        return vtable()->invoke(storage_ptr(), atl::forward<Args>(args)...);
    }

    void swap(Function& other) noexcept
    {
        Function tmp(atl::move(other));
        other = atl::move(*this);
        *this = atl::move(tmp);
    }
};

} // namespace atl
