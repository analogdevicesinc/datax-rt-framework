# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
find_package(DataxRtFramework 0.4.0 REQUIRED)

project(host_posix LANGUAGES CXX C)

add_executable(app
    src/main.cpp
)

target_link_libraries(app
    dxrt::gain
    dxrt::counter
    dxrt::thread_per_task_executor
    dxrt::in_process_link
)
