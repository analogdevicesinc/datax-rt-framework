# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# arm-none-eabi — generic
# Resolves CROSS_COMPILE: cache → CROSS_COMPILE env → Zephyr SDK → PATH

if(NOT DEFINED CROSS_COMPILE)
    if(DEFINED ENV{CROSS_COMPILE})
        set(_dxrt_prefix "$ENV{CROSS_COMPILE}")
        set(_dxrt_prefix_source "CROSS_COMPILE env")
    elseif(DEFINED ENV{ZEPHYR_SDK_DIR})
        set(_dxrt_prefix
            "$ENV{ZEPHYR_SDK_DIR}/arm-zephyr-eabi/bin/arm-zephyr-eabi-")
        set(_dxrt_prefix_source "Zephyr SDK (ZEPHYR_SDK_DIR)")
    else()
        set(_dxrt_prefix "arm-none-eabi-")
        set(_dxrt_prefix_source "PATH default")
    endif()

    set(CROSS_COMPILE "${_dxrt_prefix}" CACHE STRING "Compiler binary prefix" FORCE)
    message(STATUS "[DXRT] CROSS_COMPILE: ${CROSS_COMPILE} (${_dxrt_prefix_source})")
    unset(_dxrt_prefix)
    unset(_dxrt_prefix_source)
else()
    message(STATUS "[DXRT] CROSS_COMPILE: ${CROSS_COMPILE} (CMake cache)")
endif()
