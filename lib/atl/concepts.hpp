/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "atl/type_traits.hpp"

namespace atl {

// Callable concepts
template<typename F, typename... Args>
concept Invocable = is_invocable_v<F, Args...>;

template<typename F, typename R, typename... Args>
concept InvocableR = is_invocable_r_v<R, F, Args...>;

template<typename From, typename To>
concept convertible_to = is_convertible_v<From, To>;

} // namespace atl
