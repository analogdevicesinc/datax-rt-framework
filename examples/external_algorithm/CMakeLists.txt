# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")

# Load ext_gain_node as a framework module; the framework adds it during find_package().
list(APPEND DXRT_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node)
find_package(DataxRtFramework 0.4.0 REQUIRED)

project(external_algorithm LANGUAGES CXX C)

# Built from the repository root, the framework loaded its modules before this example, so
# DXRT_EXTRA_MODULES above came too late: add the module directly.
if(NOT TARGET dxrt::ext_gain_node)
    add_subdirectory(ext_gain_node)
endif()

add_executable(app main.cpp)
enable_testing()
add_test(NAME external_algorithm_gain COMMAND app)

target_link_libraries(app PRIVATE
    dxrt::counter
    dxrt::external_node
    dxrt::ext_gain_node
)
