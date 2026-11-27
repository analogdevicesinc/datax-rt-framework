/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * @file logging.hpp
 * @brief Unified logging abstraction
 *
 * @section logging_usage Usage
 *
 * @code{.cpp}
 * #include "logging.hpp"
 *
 * DXRT_LOG_MODULE_REGISTER(my_module, DXRT_LOG_LEVEL);
 *
 * void foo() {
 *     DXRT_LOG_INF("Hello %d", 42);
 *     DXRT_LOG_DBG("Debug info: %s", str);
 *     DXRT_LOG_WRN("Warning message");
 *     DXRT_LOG_ERR("Error occurred: %d", err);
 * }
 * @endcode
 *
 * On Zephyr, DXRT_LOG_MODULE_REGISTER and DXRT_LOG_MODULE_DECLARE wrap Zephyr's own
 * LOG_MODULE_REGISTER and LOG_MODULE_DECLARE and are required for the DXRT_LOG_* macros.
 *
 * \rst
 * .. seealso::
 *
 *    :doc:`/reference/logging` for complete documentation including
 *    configuration options and best practices.
 * \endrst
 */

#pragma once

#include <stdio.h>

/*
 * Translation units built outside that flow — out-of-tree consumers, standalone test
 * harnesses, IDE/clangd sessions without a generated config header — would otherwise
 * leave the symbol undefined. The preprocessor evaluates an undefined identifier as 0,
 * which silently compiles out *all* logging with no diagnostic.
 */
#ifndef DXRT_LOG_LEVEL
#    warning \
        "DXRT_LOG_LEVEL is not defined; defaulting to LOG_LEVEL_INF (3). \
Ensure dxrt_config.h is force-included, or pass -DDXRT_LOG_LEVEL explicitly."
#    define DXRT_LOG_LEVEL 3
#endif

#if defined(DXRT_PLATFORM_ZEPHYR)
#    include <zephyr/logging/log.h>

#    define DXRT_ZEPHYR_LOG_SOURCE_USE(name) \
        [[maybe_unused]] static const struct log_source_const_data* _dxrt_zephyr_log_const_data() \
        { \
            extern const struct log_source_const_data Z_LOG_ITEM_CONST_DATA(name); \
            return &Z_LOG_ITEM_CONST_DATA(name); \
        } \
        [[maybe_unused]] static struct log_source_dynamic_data* _dxrt_zephyr_log_dynamic_data() \
        { \
            extern struct log_source_dynamic_data LOG_ITEM_DYNAMIC_DATA(name); \
            return &LOG_ITEM_DYNAMIC_DATA(name); \
        } \
        static_assert(true, "DXRT_LOG_MODULE_USE(" #name ")")

#    define DXRT_ZEPHYR_LOG_CURRENT_SOURCE_USE() \
        [[maybe_unused]] static inline const struct log_source_const_data* \
        _dxrt_zephyr_log_const_data() \
        { \
            return __log_current_const_data; \
        } \
        [[maybe_unused]] static inline struct log_source_dynamic_data* \
        _dxrt_zephyr_log_dynamic_data() \
        { \
            return __log_current_dynamic_data; \
        } \
        static_assert(true, "DXRT_LOG_MODULE_REGISTER/DECLARE")

// Zephyr's own registration macros stay untouched; the wrappers only add the accessors the
// DXRT_LOG_* macros need. Zephyr's expansion ends without a semicolon, so one is added here
// and the caller's semicolon is absorbed by the static_assert in the accessor macro.
// Zephyr declares the module data extern before defining it with a section attribute, which
// clang (clang-tidy, clangd) reports as -Wsection although GCC accepts it.
#    if defined(__clang__)
#        define DXRT_ZEPHYR_LOG_REGISTER_PUSH() \
            _Pragma("clang diagnostic push") _Pragma("clang diagnostic ignored \"-Wsection\"")
#        define DXRT_ZEPHYR_LOG_REGISTER_POP() _Pragma("clang diagnostic pop")
#    else
#        define DXRT_ZEPHYR_LOG_REGISTER_PUSH()
#        define DXRT_ZEPHYR_LOG_REGISTER_POP()
#    endif

#    define DXRT_LOG_MODULE_REGISTER(...) \
        DXRT_ZEPHYR_LOG_REGISTER_PUSH() \
        LOG_MODULE_REGISTER(__VA_ARGS__); \
        DXRT_ZEPHYR_LOG_REGISTER_POP() \
        DXRT_ZEPHYR_LOG_CURRENT_SOURCE_USE()

#    define DXRT_LOG_MODULE_DECLARE(...) \
        LOG_MODULE_DECLARE(__VA_ARGS__); \
        DXRT_ZEPHYR_LOG_CURRENT_SOURCE_USE()

#    define DXRT_LOG_MODULE_USE(name) DXRT_ZEPHYR_LOG_SOURCE_USE(name)

#    define DXRT_ZEPHYR_LOG_SOURCE() \
        COND_CODE_1( \
            CONFIG_LOG_RUNTIME_FILTERING, \
            (_dxrt_zephyr_log_dynamic_data()), \
            (_dxrt_zephyr_log_const_data()) \
        )

#    define DXRT_ZEPHYR_LOG(level, ...) \
        do { \
            _Pragma("GCC diagnostic push") _Pragma( \
                "GCC diagnostic ignored \"-Wshadow\"" \
            ) static const uint32_t __log_level __unused = DXRT_LOG_LEVEL; \
            _Pragma("GCC diagnostic ignored \"-Wcast-qual\"") \
                _Pragma("GCC diagnostic ignored \"-Wdouble-promotion\"") \
                    Z_LOG2(level, 0, DXRT_ZEPHYR_LOG_SOURCE(), __VA_ARGS__); \
            _Pragma("GCC diagnostic pop") \
        } while (false)

// Zephyr's own LOG_ERR/WRN/INF/DBG stay untouched; these wrappers suppress the warnings from
// their internal macro expansions.
// NOLINTBEGIN(cppcoreguidelines-pro-type-cstyle-cast,cppcoreguidelines-avoid-do-while,readability-simplify-boolean-expr)
#    define DXRT_LOG_ERR(...) DXRT_ZEPHYR_LOG(LOG_LEVEL_ERR, __VA_ARGS__)
#    define DXRT_LOG_WRN(...) DXRT_ZEPHYR_LOG(LOG_LEVEL_WRN, __VA_ARGS__)
#    define DXRT_LOG_INF(...) DXRT_ZEPHYR_LOG(LOG_LEVEL_INF, __VA_ARGS__)
#    define DXRT_LOG_DBG(...) DXRT_ZEPHYR_LOG(LOG_LEVEL_DBG, __VA_ARGS__)
// NOLINTEND(cppcoreguidelines-pro-type-cstyle-cast,cppcoreguidelines-avoid-do-while,readability-simplify-boolean-expr)

#else
// Log levels (matches zephyr/logging/log_core.h)
#    define LOG_LEVEL_NONE 0
#    define LOG_LEVEL_ERR 1
#    define LOG_LEVEL_WRN 2
#    define LOG_LEVEL_INF 3
#    define LOG_LEVEL_DBG 4

/**
 * @brief Bind _log_module_name (used by DXRT_LOG_* macros) in the current scope
 *
 * The module name is a pure compile-time string, so there's nothing to
 * "register" in a single translation unit -- this can be invoked anywhere a
 * module identity is needed: at namespace scope for "one module per file",
 * or as a private static class member so each class keeps its own module
 * identity even when several such classes share a translation unit.
 * The level parameter is ignored at runtime (compile-time DXRT_LOG_LEVEL is used).
 */
#    define DXRT_LOG_MODULE_USE(name) \
        static constexpr const char* const _log_module_name __attribute__((unused)) = #name

// Same names as the Zephyr backend, where registration and declaration differ.
#    define DXRT_LOG_MODULE_REGISTER(name, level) DXRT_LOG_MODULE_USE(name)
#    define DXRT_LOG_MODULE_DECLARE(name, level) DXRT_LOG_MODULE_USE(name)


// NOLINTBEGIN(cppcoreguidelines-pro-type-cstyle-cast,cppcoreguidelines-avoid-do-while,readability-simplify-boolean-expr)
#    if DXRT_LOG_LEVEL >= LOG_LEVEL_ERR
#        define DXRT_LOG_ERR(fmt, ...) \
            do { \
                printf("[ERR][%s] %s: " fmt "\r\n", _log_module_name, __func__, ##__VA_ARGS__); \
            } while (false)
#    else
#        define DXRT_LOG_ERR(...) \
            do { \
            } while (false)
#    endif

#    if DXRT_LOG_LEVEL >= LOG_LEVEL_WRN
#        define DXRT_LOG_WRN(fmt, ...) \
            do { \
                printf("[WRN][%s] %s: " fmt "\r\n", _log_module_name, __func__, ##__VA_ARGS__); \
            } while (false)
#    else
#        define DXRT_LOG_WRN(...) \
            do { \
            } while (false)
#    endif

#    if DXRT_LOG_LEVEL >= LOG_LEVEL_INF
#        define DXRT_LOG_INF(fmt, ...) \
            do { \
                printf("[INF][%s] %s: " fmt "\r\n", _log_module_name, __func__, ##__VA_ARGS__); \
            } while (false)
#    else
#        define DXRT_LOG_INF(...) \
            do { \
            } while (false)
#    endif

#    if DXRT_LOG_LEVEL >= LOG_LEVEL_DBG
#        define DXRT_LOG_DBG(fmt, ...) \
            do { \
                printf("[DBG][%s] %s: " fmt "\r\n", _log_module_name, __func__, ##__VA_ARGS__); \
            } while (false)
#    else
#        define DXRT_LOG_DBG(...) \
            do { \
            } while (false)
#    endif
// NOLINTEND(cppcoreguidelines-pro-type-cstyle-cast,cppcoreguidelines-avoid-do-while,readability-simplify-boolean-expr)

#endif // DXRT_PLATFORM_ZEPHYR
