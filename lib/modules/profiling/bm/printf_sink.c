/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdarg.h>

int __wrap_printf(const char* fmt, ...)
{
    (void) fmt;
    return 0;
}

int __wrap_vprintf(const char* fmt, va_list args)
{
    (void) fmt;
    (void) args;
    return 0;
}
