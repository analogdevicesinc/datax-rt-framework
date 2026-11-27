/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdlib.h>

#ifdef NDEBUG
#    define assert(e) ((void) 0)
#    define always_assert(e) ((e) ? void(0) : abort())
#else
#    define assert(e) ((e) ? void(0) : abort())
#    define always_assert(e) assert(e)
#endif
