# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "noos" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "apard32690/max32690/m4" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
find_package(DataxRtFramework 0.4.0 REQUIRED)
project(no_os_demo LANGUAGES C CXX ASM)

add_executable(no_os_demo
    src/main.cpp
)

target_link_libraries(no_os_demo PRIVATE
    dxrt_core
    dxrt::gain
    dxrt::ad7124
    dxrt::bpf
    dxrt::iio
    dxrt::iio_sink
    dxrt::counter
)

if(DXRT_WITH_PROFILING)
    target_link_libraries(no_os_demo PRIVATE dxrt::profiling)
endif()
