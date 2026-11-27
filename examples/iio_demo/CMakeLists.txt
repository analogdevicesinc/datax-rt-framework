# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "zephyr" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "apard32690/max32690/m4" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
find_package(DataxRtFramework 0.4.0 REQUIRED)
project(iio_demo LANGUAGES CXX C)

target_link_libraries(app PRIVATE
    dxrt::gain
    dxrt::iio
    dxrt::counter
)

if(DXRT_WITH_PROFILING)
    target_link_libraries(app PRIVATE dxrt::profiling)
endif()

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
