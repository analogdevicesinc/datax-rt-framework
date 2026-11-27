# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `platform` component: validates DXRT_PLATFORM and DXRT_LOG_LEVEL.

include_guard(GLOBAL)

include(modules/utils)
include("${CMAKE_CURRENT_LIST_DIR}/../logging.cmake")

# Platform configuration
dxrt_get(DXRT_PLATFORM)
if(NOT DXRT_PLATFORM MATCHES "^(zephyr|bm|posix|noos)$")
    dxrt_log(FATAL
        "Invalid DXRT_PLATFORM: ${DXRT_PLATFORM}\n"
        "     Valid options: zephyr, bm, posix, noos"
    )
endif()
string(TOUPPER "${DXRT_PLATFORM}" _platform_upper)
set("DXRT_PLATFORM_${_platform_upper}" 1)
dxrt_log(INFO "Platform: ${DXRT_PLATFORM}")

# Logging configuration
dxrt_get(DXRT_LOG_LEVEL)
if(NOT DEFINED DXRT_LOG_LEVEL OR DXRT_LOG_LEVEL STREQUAL "")
    set(DXRT_LOG_LEVEL 3)
elseif(NOT DXRT_LOG_LEVEL MATCHES "^[0-4]$")
    dxrt_log(FATAL
        "Invalid DXRT_LOG_LEVEL: ${DXRT_LOG_LEVEL}\n"
        "     Valid options: 0 (none), 1 (err), 2 (wrn), 3 (inf), 4 (dbg)"
    )
endif()
dxrt_log(INFO "Log level: ${DXRT_LOG_LEVEL}")
