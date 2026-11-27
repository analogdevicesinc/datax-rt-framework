# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# First find_package(DataxRtFramework) after project(). Too late to select a toolchain or load
# Zephyr, so it is only accepted where the application already did that:
#
#   posix, noos, bm  an already-configured compiler or explicit CMAKE_TOOLCHAIN_FILE
#   zephyr    Zephyr already loaded for a board (BOARD); the board is checked against the target
#
# Anything else fails with the call order to use.

if(DXRT_PLATFORM STREQUAL "zephyr")
    if(NOT Zephyr_FOUND OR NOT BOARD)
        set(_dxrt_late_reason "Zephyr is loaded before project()")
    endif()
elseif(NOT DXRT_PLATFORM STREQUAL "posix" AND NOT CMAKE_TOOLCHAIN_FILE
        AND NOT CMAKE_C_COMPILER_LOADED AND NOT CMAKE_CXX_COMPILER_LOADED)
    set(_dxrt_late_reason "platform '${DXRT_PLATFORM}' needs an already-configured compiler")
endif()
if(_dxrt_late_reason)
    dxrt_log(FATAL
        "find_package(DataxRtFramework) was called after project(), where ${_dxrt_late_reason}. "
        "Call find_package(DataxRtFramework) before project()."
    )
endif()
unset(_dxrt_late_reason)
