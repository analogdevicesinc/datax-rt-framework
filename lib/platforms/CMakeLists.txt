# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

if(DXRT_PLATFORM STREQUAL "zephyr")
    add_subdirectory(zephyr)
elseif(DXRT_PLATFORM STREQUAL "posix")
    add_subdirectory(posix)
elseif(DXRT_PLATFORM STREQUAL "bm")
    add_subdirectory(bm)
elseif(DXRT_PLATFORM STREQUAL "noos")
    find_package(noos REQUIRED)
endif()
