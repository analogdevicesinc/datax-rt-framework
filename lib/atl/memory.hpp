/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdlib.h>

#include "atl/algorithm.hpp"
#include "atl/fwassert.hpp"
#include "atl/utility.hpp"

namespace atl {

template<typename T>
[[nodiscard]] inline T* aligned_allocate(const size_t count, size_t alignment = 0)
{
    if (count == 0) {
        return nullptr;
    }
    if (alignment == 0) {
        alignment = alignof(T);
    }
    assert((alignment & (alignment - 1)) == 0 && "alignment must be a power of two");
    alignment = atl::max(alignment, atl::max(alignof(T), sizeof(void*)));

    size_t size = count * sizeof(T);
    // Round up to next multiple of alignment (required by aligned_alloc)
    size = (size + alignment - 1) & ~(alignment - 1);
#if defined(CONFIG_NEWLIB_LIBC) || defined(CONFIG_MINIMAL_LIBC)
    return static_cast<T*>(malloc(size));
#else
    return static_cast<T*>(aligned_alloc(alignment, size));
#endif
}

template<typename T>
struct default_deleter
{
    constexpr default_deleter() noexcept = default;

    // Converting constructor for derived-to-base conversion
    template<typename U>
        requires atl::is_convertible_v<U*, T*>
    constexpr default_deleter(const default_deleter<U>&) noexcept
    {
    }

    void operator()(T* ptr) const
    {
        static_assert(sizeof(T), "Can't delete pointer to incomplete type");

        delete ptr;
    }
};

template<typename T>
struct default_deleter<T[]>
{
    constexpr default_deleter() noexcept = default;

    void operator()(T* ptr) const
    {
        static_assert(sizeof(T), "Can't delete pointer to incomplete type");

        delete[] ptr;
    }
};

template<typename T>
struct free_deleter
{
    void operator()(T* ptr) const { free(ptr); }
};

template<typename T, typename Deleter = default_deleter<T>>
class UniquePtr
{
    template<typename U, typename E>
    friend class UniquePtr;

public:
    using element_type = atl::remove_extent_t<T>;

private:
    element_type* m_ptr = nullptr;
    [[no_unique_address]] Deleter m_deleter;

public:
    constexpr UniquePtr() noexcept = default;

    constexpr UniquePtr(atl::nullptr_t) noexcept : m_ptr(nullptr) {}

    explicit UniquePtr(element_type* ptr) noexcept : m_ptr(ptr) {}

    UniquePtr(element_type* ptr, const Deleter& deleter) noexcept : m_ptr(ptr), m_deleter(deleter)
    {
    }

    UniquePtr(const UniquePtr&) = delete;
    UniquePtr& operator=(const UniquePtr&) = delete;

    UniquePtr(UniquePtr&& other) noexcept :
        m_ptr(atl::exchange(other.m_ptr, nullptr)),
        m_deleter(atl::move(other.m_deleter))
    {
    }

    // Converting move constructor (for derived-to-base conversion, non-arrays only)
    template<typename U, typename E>
        requires(atl::is_convertible_v<U*, element_type*> && !atl::is_array_v<T>)
    UniquePtr(UniquePtr<U, E>&& other) noexcept :
        m_ptr(other.release()),
        m_deleter(atl::move(other.m_deleter))
    {
    }

    UniquePtr& operator=(UniquePtr&& other) noexcept
    {
        if (this != &other) {
            reset(other.release()); // Release other, take ownership
            m_deleter = atl::move(other.m_deleter);
        }
        return *this;
    }

    // Converting move assignment (for derived-to-base conversion, non-arrays only)
    template<typename U, typename E>
        requires(atl::is_convertible_v<U*, element_type*> && !atl::is_array_v<T>)
    UniquePtr& operator=(UniquePtr<U, E>&& other) noexcept
    {
        reset(other.release());
        return *this;
    }

    UniquePtr& operator=(atl::nullptr_t) noexcept
    {
        reset();
        return *this;
    }

    ~UniquePtr()
    {
        if (m_ptr) {
            m_deleter(m_ptr);
        }
    }

    // Release: Relinquish ownership without destroying
    element_type* release() noexcept { return atl::exchange(m_ptr, nullptr); }

    // Reset: Destroy old resource, take new one
    void reset(element_type* ptr = nullptr) noexcept
    {
        element_type* old_ptr = atl::exchange(m_ptr, ptr);
        if (old_ptr) {
            m_deleter(old_ptr);
        }
    }

    [[nodiscard]] element_type* get() const noexcept { return m_ptr; }

    [[nodiscard]] Deleter& get_deleter() noexcept { return m_deleter; }

    [[nodiscard]] const Deleter& get_deleter() const noexcept { return m_deleter; }

    explicit operator bool() const noexcept { return m_ptr != nullptr; }

    bool operator==(atl::nullptr_t) const noexcept { return m_ptr == nullptr; }

    atl::remove_reference_t<element_type>& operator*() const noexcept
        requires(!atl::is_array_v<T>)
    {
        return *m_ptr;
    }

    element_type* operator->() const noexcept
        requires(!atl::is_array_v<T>)
    {
        return m_ptr;
    }

    element_type& operator[](size_t index) const noexcept
        requires(atl::is_unbounded_array_v<T>)
    {
        return m_ptr[index];
    }
};

// make_unique for single objects
template<typename T, typename... Args>
    requires(!atl::is_array_v<T>)
UniquePtr<T> make_unique(Args&&... args)
{
    return UniquePtr<T>(new T(atl::forward<Args>(args)...));
}

// make_unique for unbounded arrays: make_unique<T[]>(n)
template<typename T>
    requires atl::is_unbounded_array_v<T>
UniquePtr<T> make_unique(size_t n)
{
    using Elem = atl::remove_extent_t<T>;
    return UniquePtr<T>(new Elem[n]());
}

// make_unique for bounded arrays: deleted
template<typename T, typename... Args>
    requires atl::is_bounded_array_v<T>
void make_unique(Args&&...) = delete;

namespace detail {
    struct RcControlBlockBase
    {
        size_t ref_count{1};
        virtual void destroy() = 0;
        virtual ~RcControlBlockBase() = default;
    };

    /**
     * @brief Control block for separately allocated objects
     */
    template<typename T, typename Deleter>
    struct RcControlBlockPtr final : RcControlBlockBase
    {
        [[no_unique_address]] Deleter deleter;
        T* ptr;

        RcControlBlockPtr(T* p, const Deleter& d) : deleter(d), ptr(p) {}

        void destroy() override
        {
            if (ptr) {
                deleter(ptr);
                ptr = nullptr;
            }
        }
    };

    /**
     * @brief Control block with embedded object (single allocation, like make_shared)
     */
    template<typename T>
    struct RcControlBlockInplace final : RcControlBlockBase
    {
        alignas(T) unsigned char storage[sizeof(T)];

        T* get() { return reinterpret_cast<T*>(storage); }

        template<typename... Args>
        void construct(Args&&... args)
        {
            new (storage) T(atl::forward<Args>(args)...);
        }

        void destroy() override { get()->~T(); }
    };
} // namespace detail

/**
 * @brief Non-atomic reference-counted smart pointer
 *
 * Similar to std::shared_ptr but WITHOUT atomic operations.
 * NOT thread-safe - use only in single-threaded contexts or with
 * external synchronization.
 *
 * Named after Rust's Rc<T> (non-atomic) vs Arc<T> (atomic).
 *
 * @tparam T Type of managed object
 */
template<typename T>
class RcPtr
{
    // Private constructor for make_rc (inplace allocation)
    RcPtr(T* ptr, detail::RcControlBlockBase* ctrl) noexcept : m_ptr(ptr), m_ctrl(ctrl) {}

    template<typename U, typename... Args>
    friend RcPtr<U> make_rc(Args&&... args);

public:
    constexpr RcPtr() noexcept = default;

    constexpr RcPtr(atl::nullptr_t) noexcept {}

    explicit RcPtr(T* ptr)
    {
        if (ptr) {
            m_ctrl =
                new detail::RcControlBlockPtr<T, default_deleter<T>>(ptr, default_deleter<T>{});
            m_ptr = ptr;
        }
    }

    template<typename Deleter>
        requires requires(Deleter d, T* p) { d(p); }
    RcPtr(T* ptr, const Deleter& deleter)
    {
        if (ptr) {
            m_ctrl = new detail::RcControlBlockPtr<T, Deleter>(ptr, deleter);
            m_ptr = ptr;
        }
    }

    template<typename Deleter>
    RcPtr(UniquePtr<T, Deleter>&& unique_ptr) :
        RcPtr(unique_ptr.release(), unique_ptr.get_deleter())
    {
    }

    // NOLINTBEGIN(clang-analyzer-cplusplus.NewDelete) - false positive: copy ctor increments ref
    // count
    RcPtr(const RcPtr& other) noexcept : m_ptr(other.m_ptr), m_ctrl(other.m_ctrl)
    {
        if (m_ctrl) {
            ++m_ctrl->ref_count;
        }
    }

    // NOLINTEND(clang-analyzer-cplusplus.NewDelete)

    template<typename U>
        requires atl::is_convertible_v<U*, T*>
    RcPtr(const RcPtr<U>& other) noexcept : m_ptr(other.m_ptr), m_ctrl(other.m_ctrl)
    {
        if (m_ctrl) {
            ++m_ctrl->ref_count;
        }
    }

    RcPtr& operator=(const RcPtr& other) noexcept
    {
        if (this != &other) {
            drop_ref();
            m_ptr = other.m_ptr;
            m_ctrl = other.m_ctrl;
            if (m_ctrl) {
                ++m_ctrl->ref_count;
            }
        }
        return *this;
    }

    template<typename U>
        requires atl::is_convertible_v<U*, T*>
    RcPtr& operator=(const RcPtr<U>& other) noexcept
    {
        drop_ref();
        m_ptr = other.m_ptr;
        m_ctrl = other.m_ctrl;
        if (m_ctrl) {
            ++m_ctrl->ref_count;
        }
        return *this;
    }

    RcPtr(RcPtr&& other) noexcept :
        m_ptr(atl::exchange(other.m_ptr, nullptr)),
        m_ctrl(atl::exchange(other.m_ctrl, nullptr))
    {
    }

    template<typename U>
        requires atl::is_convertible_v<U*, T*>
    RcPtr(RcPtr<U>&& other) noexcept :
        m_ptr(atl::exchange(other.m_ptr, nullptr)),
        m_ctrl(atl::exchange(other.m_ctrl, nullptr))
    {
    }

    RcPtr& operator=(RcPtr&& other) noexcept
    {
        if (this != &other) {
            drop_ref();
            m_ptr = atl::exchange(other.m_ptr, nullptr);
            m_ctrl = atl::exchange(other.m_ctrl, nullptr);
        }
        return *this;
    }

    template<typename U>
        requires atl::is_convertible_v<U*, T*>
    RcPtr& operator=(RcPtr<U>&& other) noexcept
    {
        drop_ref();
        m_ptr = atl::exchange(other.m_ptr, nullptr);
        m_ctrl = atl::exchange(other.m_ctrl, nullptr);
        return *this;
    }

    RcPtr& operator=(atl::nullptr_t) noexcept
    {
        reset();
        return *this;
    }

    ~RcPtr() { drop_ref(); }

    void reset(T* ptr = nullptr)
    {
        drop_ref();
        if (ptr) {
            m_ctrl =
                new detail::RcControlBlockPtr<T, default_deleter<T>>(ptr, default_deleter<T>{});
            m_ptr = ptr;
        }
    }

    template<typename Deleter>
        requires requires(Deleter d, T* p) { d(p); }
    void reset(T* ptr, const Deleter& deleter)
    {
        drop_ref();
        if (ptr) {
            m_ctrl = new detail::RcControlBlockPtr<T, Deleter>(ptr, deleter);
            m_ptr = ptr;
        }
    }

    [[nodiscard]] T* get() const noexcept { return m_ptr; }

    [[nodiscard]] size_t use_count() const noexcept { return m_ctrl ? m_ctrl->ref_count : 0; }

    [[nodiscard]] bool unique() const noexcept { return use_count() == 1; }

    explicit operator bool() const noexcept { return m_ptr != nullptr; }

    bool operator==(atl::nullptr_t) const noexcept { return m_ptr == nullptr; }

    bool operator==(const RcPtr& other) const noexcept { return m_ptr == other.m_ptr; }

    atl::remove_reference_t<T>& operator*() const noexcept { return *m_ptr; }

    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDelete)
    T* operator->() const noexcept { return m_ptr; }

private:
    // Allow other RcPtr instantiations to access private members (for converting constructors)
    template<typename U>
    friend class RcPtr;

    void drop_ref()
    {
        if (m_ctrl) {
            if (--m_ctrl->ref_count == 0) {
                m_ctrl->destroy();
                delete m_ctrl;
            }
        }
        m_ptr = nullptr;
        m_ctrl = nullptr;
    }

    T* m_ptr = nullptr;
    detail::RcControlBlockBase* m_ctrl = nullptr;
};

//-------------------------------------------------------------------------
// Factory function (single allocation for control block + object)
//-------------------------------------------------------------------------

template<typename T, typename... Args>
RcPtr<T> make_rc(Args&&... args)
{
    auto* ctrl = new detail::RcControlBlockInplace<T>();
    ctrl->construct(atl::forward<Args>(args)...);
    return RcPtr<T>(ctrl->get(), ctrl);
}
} // namespace atl
