/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/concepts.hpp"
#include "atl/fwassert.hpp"
#include "atl/utility.hpp"

namespace atl {

struct NoneT
{
    // This deletes the default constructor to ensure users can't create their own instances easily.
    explicit constexpr NoneT(int) {}
};

inline constexpr NoneT None{0};

template<class T>
class Option;

namespace detail {

    template<typename>
    inline constexpr bool is_option = false;

    template<typename U>
    inline constexpr bool is_option<Option<U>> = true;

    // Primary template for value types
    template<typename T>
    class OptionStorage
    {
    protected:
        union
        {
            char raw;
            T payload;
        };

        bool is_active{};

        constexpr OptionStorage() noexcept : raw(0) {}

        template<typename Arg, typename... Args>
        constexpr OptionStorage(Arg&& arg, Args&&... args) :
            payload(atl::forward<Arg>(arg), atl::forward<Args>(args)...),
            is_active(true)
        {
        }

        constexpr OptionStorage(const OptionStorage&)
            requires(atl::is_trivially_copyable_v<T>)
        = default;

        constexpr OptionStorage(const OptionStorage& other)
            requires(!atl::is_trivially_copyable_v<T>)
            : raw(0)
        {
            if (other.is_active) {
                new (&payload) T(other.payload);
                is_active = true;
            }
        }

        constexpr OptionStorage(OptionStorage&&)
            requires(atl::is_trivially_copyable_v<T>)
        = default;

        constexpr OptionStorage(OptionStorage&& other) noexcept(
            noexcept(T(atl::move(atl::declval<T&>())))
        )
            requires(!atl::is_trivially_copyable_v<T>)
            : raw(0)
        {
            if (other.is_active) {
                new (&payload) T(atl::move(other.payload));
                is_active = true;
            }
        }

        constexpr OptionStorage& operator=(const OptionStorage&)
            requires(atl::is_trivially_copyable_v<T>)
        = default;

        constexpr OptionStorage& operator=(const OptionStorage& other)
            requires(!atl::is_trivially_copyable_v<T>)
        {
            if (this == &other) {
                return *this;
            }

            if (is_active && other.is_active) {
                payload = other.payload;
            } else if (is_active) {
                clear();
            } else if (other.is_active) {
                new (&payload) T(other.payload);
                is_active = true;
            }
            return *this;
        }

        constexpr OptionStorage& operator=(OptionStorage&&)
            requires(atl::is_trivially_copyable_v<T>)
        = default;

        constexpr OptionStorage& operator=(OptionStorage&& other) noexcept(
            noexcept(atl::declval<T&>() = atl::move(atl::declval<T&>()))
            && noexcept(T(atl::move(atl::declval<T&>())))
        )
            requires(!atl::is_trivially_copyable_v<T>)
        {
            if (this == &other) {
                return *this;
            }

            if (is_active && other.is_active) {
                payload = atl::move(other.payload);
            } else if (is_active) {
                clear();
            } else if (other.is_active) {
                new (&payload) T(atl::move(other.payload));
                is_active = true;
            }
            return *this;
        }

        constexpr ~OptionStorage()
            requires(atl::is_trivially_destructible_v<T>)
        = default;

        constexpr ~OptionStorage()
            requires(!atl::is_trivially_destructible_v<T>)
        {
            clear();
        }

        [[nodiscard]] constexpr bool has_value() const noexcept { return is_active; }

        [[nodiscard]] constexpr T& ref() noexcept { return payload; }

        [[nodiscard]] constexpr const T& ref() const noexcept { return payload; }

        template<typename... Args>
        constexpr void emplace(Args&&... args)
        {
            new (&payload) T(atl::forward<Args>(args)...);
            is_active = true;
        }

        constexpr void clear()
        {
            if (is_active) {
                payload.~T();
                is_active = false;
            }
        }

        constexpr void swap(OptionStorage& other)
        {
            if (is_active && other.is_active) {
                atl::swap(payload, other.payload);
            } else if (is_active) {
                new (&other.payload) T(atl::move(payload));
                other.is_active = true;
                clear();
            } else if (other.is_active) {
                new (&payload) T(atl::move(other.payload));
                is_active = true;
                other.clear();
            }
        }
    };

    // Reference specialization - stores T*
    template<typename T>
    class OptionStorage<T&>
    {
    protected:
        T* ptr{nullptr};

        constexpr OptionStorage() noexcept = default;

        [[nodiscard]] constexpr bool has_value() const noexcept { return ptr != nullptr; }

        [[nodiscard]] constexpr T& ref() noexcept { return *ptr; }

        [[nodiscard]] constexpr T& ref() const noexcept { return *ptr; }

        constexpr void emplace(T& obj) noexcept { ptr = &obj; }

        constexpr void clear() noexcept { ptr = nullptr; }

        constexpr void swap(OptionStorage& other) noexcept
        {
            T* tmp = ptr;
            ptr = other.ptr;
            other.ptr = tmp;
        }
    };

    // Void specialization - pure boolean flag
    template<>
    class OptionStorage<void>
    {
    protected:
        bool is_active{};

        constexpr OptionStorage() noexcept = default;

        [[nodiscard]] constexpr bool has_value() const noexcept { return is_active; }

        constexpr void emplace() noexcept { is_active = true; }

        constexpr void clear() noexcept { is_active = false; }

        constexpr void swap(OptionStorage& other) noexcept
        {
            bool tmp = is_active;
            is_active = other.is_active;
            other.is_active = tmp;
        }
    };

} // namespace detail

template<class T>
class Option : private detail::OptionStorage<T>
{
    using Storage = detail::OptionStorage<T>;

    static constexpr bool is_ref = atl::is_lvalue_reference_v<T>;
    static constexpr bool is_void = atl::is_void_v<T>;
    static constexpr bool is_value = !is_ref && !is_void;
    // Use char as placeholder for void to avoid forming void& in disabled method signatures
    using ValueType = atl::conditional_t<is_void, char, atl::remove_reference_t<T>>;

    static_assert(
        !atl::is_const_v<ValueType> || is_ref,
        "const qualified non-reference types are not allowed"
    );

public:
    constexpr Option() noexcept = default;

    constexpr Option(NoneT) noexcept : Storage() {}

    template<class Arg, class... Args>
        requires(
            is_value && !detail::is_option<atl::remove_cvref_t<Arg>>
            && !atl::is_same_v<atl::remove_cvref_t<Arg>, NoneT>
        )
    constexpr Option(Arg&& arg, Args&&... args) :
        Storage(atl::forward<Arg>(arg), atl::forward<Args>(args)...)
    {
    }

    constexpr Option(ValueType& obj) noexcept
        requires(is_ref)
    {
        Storage::emplace(obj);
    }

    constexpr Option(const Option&) = default;

    constexpr Option(Option&& other) noexcept
        requires(!is_value)
    = default;
    constexpr Option(Option&&)
        requires(is_value && atl::is_trivially_copyable_v<T>)
    = default;

    constexpr Option(Option&& other) noexcept(noexcept(T(atl::move(atl::declval<T&>()))))
        requires(is_value && !atl::is_trivially_copyable_v<T>)
        : Storage(static_cast<Storage&&>(other))
    {
        other.reset();
    }

    constexpr ~Option() = default;

    constexpr Option& operator=(const Option&) = default;
    constexpr Option& operator=(Option&&) = default;

    constexpr Option& operator=(NoneT) noexcept
    {
        reset();
        return *this;
    }

    constexpr void swap(Option& other) noexcept(!is_value) { Storage::swap(other); }

    constexpr Option<T> insert(auto&&... args)
        requires(is_value)
    {
        Option<T> tmp{atl::forward<decltype(args)>(args)...};
        this->swap(tmp);
        return tmp;
    }

    constexpr void reset() { Storage::clear(); }

    constexpr Option<T> take()
        requires(is_value)
    {
        Option<T> temp;
        this->swap(temp);
        return temp;
    }

    constexpr void emplace() noexcept
        requires(is_void)
    {
        Storage::emplace();
    }

    [[nodiscard]] constexpr bool is_some() const noexcept { return Storage::has_value(); }

    [[nodiscard]] constexpr bool is_none() const noexcept { return !Storage::has_value(); }

    explicit constexpr operator bool() const noexcept { return Storage::has_value(); }

    [[nodiscard]] constexpr bool operator==(const Option& other) const noexcept(is_void)
    {
        if (Storage::has_value() != other.has_value()) {
            return false;
        }
        if constexpr (is_void) {
            return true;
        } else {
            if (!Storage::has_value()) {
                return true;
            }
            return Storage::ref() == other.ref();
        }
    }

    template<typename U>
        requires(!is_void && !atl::is_void_v<U>)
    [[nodiscard]] constexpr bool operator==(const Option<U>& other) const
    {
        if (Storage::has_value() != other.is_some()) {
            return false;
        }
        if (!Storage::has_value()) {
            return true;
        }
        return Storage::ref() == other.get_unsafe();
    }

    [[nodiscard]] constexpr bool operator==(NoneT) const noexcept { return !Storage::has_value(); }

    [[nodiscard]] constexpr bool operator<(const Option& other) const
        requires(!is_void)
    {
        if (!Storage::has_value()) {
            return other.has_value(); // None < Some
        }
        if (!other.has_value()) {
            return false; // Some > None
        }
        return Storage::ref() < other.ref();
    }

    [[nodiscard]] constexpr bool operator<=(const Option& other) const
        requires(!is_void)
    {
        return !(other < *this);
    }

    [[nodiscard]] constexpr bool operator>(const Option& other) const
        requires(!is_void)
    {
        return other < *this;
    }

    [[nodiscard]] constexpr bool operator>=(const Option& other) const
        requires(!is_void)
    {
        return !(*this < other);
    }

    [[nodiscard]] constexpr auto&& get_unsafe() && noexcept
        requires(is_value)
    {
        assert(Storage::has_value());
        return atl::move(Storage::ref());
    }

    [[nodiscard]] constexpr ValueType& get_unsafe() & noexcept
        requires(!is_void)
    {
        assert(Storage::has_value());
        return Storage::ref();
    }

    [[nodiscard]] constexpr const ValueType& get_unsafe() const& noexcept
        requires(is_value)
    {
        assert(Storage::has_value());
        return Storage::ref();
    }

    [[nodiscard]] constexpr ValueType& get_unsafe() const& noexcept
        requires(is_ref)
    {
        assert(Storage::has_value());
        return Storage::ref();
    }

    [[nodiscard]] constexpr T get_or_default() &&
        requires(is_value)
    {
        return Storage::has_value() ? atl::move(*this).get_unsafe() : T{};
    }

    [[nodiscard]] constexpr T get_or_default() const&
        requires(is_value)
    {
        return Storage::has_value() ? this->get_unsafe() : T{};
    }

    template<class U>
    [[nodiscard]] constexpr T get_or(U&& default_value) &&
        requires(is_value)
    {
        return Storage::has_value() ? atl::move(*this).get_unsafe()
                                    : T{atl::forward<U>(default_value)};
    }

    template<class U>
    [[nodiscard]] constexpr T get_or(U&& default_value) const&
        requires(is_value)
    {
        return Storage::has_value() ? this->get_unsafe() : T{atl::forward<U>(default_value)};
    }

    template<class U>
        requires(is_ref && atl::is_lvalue_reference_v<U>)
    [[nodiscard]] constexpr ValueType& get_or(U&& default_value) const& noexcept
    {
        return Storage::has_value() ? Storage::ref() : default_value;
    }

    template<atl::InvocableR<T> F>
    [[nodiscard]] constexpr T get_or_else(F&& on_none) &&
        requires(is_value)
    {
        return Storage::has_value() ? atl::move(*this).get_unsafe() : atl::forward<F>(on_none)();
    }

    template<atl::InvocableR<T> F>
    [[nodiscard]] constexpr T get_or_else(F&& on_none) const&
        requires(is_value)
    {
        return Storage::has_value() ? this->get_unsafe() : atl::forward<F>(on_none)();
    }

    template<atl::InvocableR<ValueType&> F>
    [[nodiscard]] constexpr ValueType& get_or_else(F&& on_none) const&
        requires(is_ref)
    {
        return Storage::has_value() ? Storage::ref() : atl::forward<F>(on_none)();
    }

    [[nodiscard]] constexpr Option<atl::remove_cv_t<ValueType>> cloned() const
        requires(is_ref)
    {
        using V = atl::remove_cv_t<ValueType>;
        if (Storage::has_value()) {
            return Option<V>(Storage::ref());
        }
        return Option<V>{};
    }

    template<atl::Invocable<ValueType&&> Func>
    [[nodiscard]] constexpr auto map(Func&& func) &&
        requires(is_value)
    {
        using Ret = atl::invoke_result_t<Func, ValueType&&>;
        if (Storage::has_value()) {
            return Option<Ret>(atl::forward<Func>(func)(atl::move(Storage::ref())));
        }
        return Option<Ret>{};
    }

    template<atl::Invocable<ValueType&> Func>
    [[nodiscard]] constexpr auto map(Func&& func) const&
        requires(!is_void)
    {
        using Ret = atl::invoke_result_t<Func, ValueType&>;
        if (Storage::has_value()) {
            return Option<Ret>(atl::forward<Func>(func)(Storage::ref()));
        }
        return Option<Ret>{};
    }

    template<atl::Invocable<const ValueType&> Func>
    [[nodiscard]] constexpr Option<T> filter(Func&& predicate) const
        requires(!is_void)
    {
        if (Storage::has_value() && predicate(Storage::ref())) {
            return *this;
        }
        return Option<T>{};
    }

    template<atl::Invocable<const ValueType&> Func>
    constexpr const Option<T>& inspect(Func&& func) const
        requires(!is_void)
    {
        if (Storage::has_value()) {
            func(Storage::ref());
        }
        return *this;
    }

    template<atl::Invocable<ValueType&> Func>
    constexpr Option<T>& inspect_mut(Func&& func)
        requires(!is_void)
    {
        if (Storage::has_value()) {
            func(Storage::ref());
        }
        return *this;
    }

    template<atl::Invocable<ValueType&&> Func>
    [[nodiscard]] constexpr auto and_then(Func&& func) &&
        requires(is_value)
    {
        using Ret = atl::invoke_result_t<Func, ValueType&&>;
        if (Storage::has_value()) {
            return atl::forward<Func>(func)(atl::move(Storage::ref()));
        }
        return Ret{};
    }

    template<atl::Invocable<ValueType&> Func>
    [[nodiscard]] constexpr auto and_then(Func&& func) const&
        requires(!is_void)
    {
        using Ret = atl::invoke_result_t<Func, ValueType&>;
        if (Storage::has_value()) {
            return atl::forward<Func>(func)(Storage::ref());
        }
        return Ret{};
    }

    template<atl::InvocableR<Option<T>> Func>
    [[nodiscard]] constexpr Option<T> or_else(Func&& func) &&
        requires(is_value)
    {
        if (Storage::has_value()) {
            return atl::move(*this);
        }
        return atl::forward<Func>(func)();
    }

    template<atl::InvocableR<Option<T>> Func>
    [[nodiscard]] constexpr Option<T> or_else(Func&& func) const&
        requires(is_value)
    {
        if (Storage::has_value()) {
            return *this;
        }
        return atl::forward<Func>(func)();
    }

private:
    using Storage::has_value;
};

template<class T>
constexpr Option<atl::remove_cvref_t<T>> Some(T&& value)
{
    return Option<atl::remove_cvref_t<T>>(atl::forward<T>(value));
}

} // namespace atl
