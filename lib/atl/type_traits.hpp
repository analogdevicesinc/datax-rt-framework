/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace atl {

// integral_constant
template<typename T, T V>
struct integral_constant
{
    static constexpr T value = V;
    using value_type = T;
    using type = integral_constant;

    constexpr operator value_type() const noexcept { return value; }

    constexpr value_type operator()() const noexcept { return value; }
};

template<bool B>
using bool_constant = integral_constant<bool, B>;
using true_type = bool_constant<true>;
using false_type = bool_constant<false>;

// Type identity / cv-qualifier removal
template<typename T>
struct remove_const
{
    using type = T;
};

template<typename T>
struct remove_const<const T>
{
    using type = T;
};

template<typename T>
using remove_const_t = typename remove_const<T>::type;

template<typename T>
struct remove_volatile
{
    using type = T;
};

template<typename T>
struct remove_volatile<volatile T>
{
    using type = T;
};

template<typename T>
using remove_volatile_t = typename remove_volatile<T>::type;

template<typename T>
using remove_cv_t = remove_const_t<remove_volatile_t<T>>;

template<typename T>
struct remove_cv
{
    using type = remove_cv_t<T>;
};

// Reference manipulation
template<typename T>
struct remove_reference
{
    using type = T;
};

template<typename T>
struct remove_reference<T&>
{
    using type = T;
};

template<typename T>
struct remove_reference<T&&>
{
    using type = T;
};

template<typename T>
using remove_reference_t = typename remove_reference<T>::type;

template<typename T>
using remove_cvref_t = remove_cv_t<remove_reference_t<T>>;

template<typename T>
struct remove_cvref
{
    using type = remove_cvref_t<T>;
};

template<typename T>
struct add_rvalue_reference
{
    using type = T&&;
};

template<>
struct add_rvalue_reference<void>
{
    using type = void;
};

template<>
struct add_rvalue_reference<const void>
{
    using type = const void;
};

template<>
struct add_rvalue_reference<volatile void>
{
    using type = volatile void;
};

template<>
struct add_rvalue_reference<const volatile void>
{
    using type = const volatile void;
};

template<typename T>
using add_rvalue_reference_t = typename add_rvalue_reference<T>::type;

// declval - declared only, used in unevaluated contexts
template<typename T>
add_rvalue_reference_t<T> declval() noexcept;

// Type comparisons
template<typename T, typename U>
struct is_same : false_type
{};

template<typename T>
struct is_same<T, T> : true_type
{};

template<typename T, typename U>
inline constexpr bool is_same_v = is_same<T, U>::value;

template<typename T>
struct is_const : false_type
{};

template<typename T>
struct is_const<const T> : true_type
{};

template<typename T>
inline constexpr bool is_const_v = is_const<T>::value;

template<typename T>
struct is_void : is_same<void, remove_cv_t<T>>
{};

template<typename T>
inline constexpr bool is_void_v = is_void<T>::value;

template<typename T>
struct is_lvalue_reference : false_type
{};

template<typename T>
struct is_lvalue_reference<T&> : true_type
{};

template<typename T>
inline constexpr bool is_lvalue_reference_v = is_lvalue_reference<T>::value;

// Array type traits
template<typename T>
struct is_array : false_type
{};

template<typename T>
struct is_array<T[]> : true_type
{};

template<typename T, size_t N>
struct is_array<T[N]> : true_type
{};

template<typename T>
inline constexpr bool is_array_v = is_array<T>::value;

// Pointer type traits
template<typename T>
struct is_pointer : false_type
{};

template<typename T>
struct is_pointer<T*> : true_type
{};

template<typename T>
struct is_pointer<T* const> : true_type
{};

template<typename T>
struct is_pointer<T* volatile> : true_type
{};

template<typename T>
struct is_pointer<T* const volatile> : true_type
{};

template<typename T>
inline constexpr bool is_pointer_v = is_pointer<T>::value;

// Member pointer type traits
template<typename T>
struct is_member_pointer : false_type
{};

template<typename T, typename C>
struct is_member_pointer<T C::*> : true_type
{};

template<typename T, typename C>
struct is_member_pointer<T C::* const> : true_type
{};

template<typename T, typename C>
struct is_member_pointer<T C::* volatile> : true_type
{};

template<typename T, typename C>
struct is_member_pointer<T C::* const volatile> : true_type
{};

template<typename T>
inline constexpr bool is_member_pointer_v = is_member_pointer<T>::value;

template<typename T>
struct is_bounded_array : false_type
{};

template<typename T, size_t N>
struct is_bounded_array<T[N]> : true_type
{};

template<typename T>
inline constexpr bool is_bounded_array_v = is_bounded_array<T>::value;

template<typename T>
struct is_unbounded_array : false_type
{};

template<typename T>
struct is_unbounded_array<T[]> : true_type
{};

template<typename T>
inline constexpr bool is_unbounded_array_v = is_unbounded_array<T>::value;

template<typename T>
struct remove_extent
{
    using type = T;
};

template<typename T>
struct remove_extent<T[]>
{
    using type = T;
};

template<typename T, size_t N>
struct remove_extent<T[N]>
{
    using type = T;
};

template<typename T>
using remove_extent_t = typename remove_extent<T>::type;

// Type categories
template<typename T, typename... Us>
inline constexpr bool is_any_of_v = (is_same_v<T, Us> || ...);

template<typename T>
inline constexpr bool is_integral_v = is_any_of_v<
    remove_cv_t<T>,
    bool,
    char,
    signed char,
    unsigned char,
    wchar_t,
    char8_t,
    char16_t,
    char32_t,
    short,
    unsigned short,
    int,
    unsigned int,
    long,
    unsigned long,
    long long,
    unsigned long long>;

template<typename T>
struct is_integral : bool_constant<is_integral_v<T>>
{};

template<typename T>
inline constexpr bool is_floating_point_v = is_any_of_v<remove_cv_t<T>, float, double, long double>;

template<typename T>
struct is_floating_point : bool_constant<is_floating_point_v<T>>
{};

template<typename T>
struct is_arithmetic : bool_constant<is_integral_v<T> || is_floating_point_v<T>>
{};

template<typename T>
inline constexpr bool is_arithmetic_v = is_arithmetic<T>::value;

// Type properties
template<typename T>
struct is_trivially_copyable : bool_constant<__is_trivially_copyable(T)>
{};

template<typename T>
inline constexpr bool is_trivially_copyable_v = is_trivially_copyable<T>::value;

template<typename T>
struct is_trivially_destructible : bool_constant<
#if __has_builtin(__is_trivially_destructible)
                                       __is_trivially_destructible(T)
#else
                                       __has_trivial_destructor(T)
#endif
                                       >
{};
template<typename T>
inline constexpr bool is_trivially_destructible_v = is_trivially_destructible<T>::value;

// Conditional helpers
template<bool B, typename T, typename F>
struct conditional
{
    using type = T;
};

template<typename T, typename F>
struct conditional<false, T, F>
{
    using type = F;
};

template<bool B, typename T, typename F>
using conditional_t = typename conditional<B, T, F>::type;

// is_convertible - check if From is implicitly convertible to To
template<typename From, typename To>
struct is_convertible
{
private:
    static void test(To);
    template<typename F>
    static auto check(int) -> decltype(test(declval<F>()), true_type{});
    template<typename>
    static auto check(...) -> false_type;
public:
    static constexpr bool value = decltype(check<From>(0))::value;
};

// Void specializations - void is only convertible to void
template<typename From>
struct is_convertible<From, void> : is_void<From>
{};

template<typename To>
struct is_convertible<void, To> : false_type
{};

template<>
struct is_convertible<void, void> : true_type
{};

template<typename From, typename To>
inline constexpr bool is_convertible_v = is_convertible<From, To>::value;

// nullptr_t
using nullptr_t = decltype(nullptr);

// is_function - check if T is a function type
template<typename T>
struct is_function : false_type
{};

// Specializations for all function types (non-variadic)
template<typename R, typename... Args>
struct is_function<R(Args...)> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) &> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) &&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const&&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile&&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile&&> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) & noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const & noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile & noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile & noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) && noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const && noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) volatile && noexcept> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args...) const volatile && noexcept> : true_type
{};

// Variadic function specializations
template<typename R, typename... Args>
struct is_function<R(Args..., ...)> : true_type
{};

template<typename R, typename... Args>
struct is_function<R(Args..., ...) noexcept> : true_type
{};

template<typename T>
inline constexpr bool is_function_v = is_function<T>::value;

// add_pointer - adds pointer to type (handles references)
template<typename T>
struct add_pointer
{
    using type = remove_reference_t<T>*;
};

template<typename T>
using add_pointer_t = typename add_pointer<T>::type;

// decay - applies array-to-pointer, function-to-pointer, and removes cv-qualifiers
template<typename T>
struct decay
{
private:
    using U = remove_reference_t<T>;

public:
    using type = conditional_t<
        is_array_v<U>,
        add_pointer_t<remove_extent_t<U>>,
        conditional_t<is_function_v<U>, add_pointer_t<U>, remove_cv_t<U>>>;
};

template<typename T>
using decay_t = typename decay<T>::type;

// Callable type traits

// is_invocable - check if F can be called with Args...
// If F(Args...) is invalid, the first overload is silently removed (SFINAE),
// and overload resolution picks the fallback. No hard compile error.
template<typename F, typename... Args>
struct is_invocable
{
private:
    template<typename Fn, typename... As>
    static auto test(int) -> decltype(declval<Fn>()(declval<As>()...), true_type{});
    template<typename, typename...>
    static auto test(...) -> false_type;
public:
    static constexpr bool value = decltype(test<F, Args...>(0))::value;
};

template<typename F, typename... Args>
inline constexpr bool is_invocable_v = is_invocable<F, Args...>::value;

// invoke_result - SFINAE-friendly, only has ::type when invocable
template<typename F, typename... Args>
struct invoke_result
{};

template<typename F, typename... Args>
    requires is_invocable_v<F, Args...>
struct invoke_result<F, Args...>
{
    using type = decltype(declval<F>()(declval<Args>()...));
};

template<typename F, typename... Args>
using invoke_result_t = typename invoke_result<F, Args...>::type;

// is_invocable_r - check if callable with result implicitly convertible to R
template<typename R, typename F, typename... Args>
struct is_invocable_r
{
private:
    template<typename R2>
    static void implicit_conv(R2);

    template<typename R2, typename F2, typename... Args2>
    static auto test(int)
        -> decltype(implicit_conv<R2>(declval<F2>()(declval<Args2>()...)), true_type{});

    template<typename, typename, typename...>
    static auto test(...) -> false_type;

public:
    static constexpr bool value =
        is_void_v<R> ? is_invocable_v<F, Args...> : decltype(test<R, F, Args...>(0))::value;
};

template<typename R, typename F, typename... Args>
inline constexpr bool is_invocable_r_v = is_invocable_r<R, F, Args...>::value;

union max_align_t
{
    long double ld;
    long long ll;
    void* ptr;
};

} // namespace atl
