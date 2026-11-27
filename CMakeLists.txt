# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/modules/root_setup.cmake")

project(DataxRtFramework
    VERSION 0.4.0
    LANGUAGES C CXX
)

find_program(CCACHE_FOUND ccache)
if(CCACHE_FOUND)
    message(STATUS "[DXRT] Using ccache")
    set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE ccache)
endif()

if(DEFINED DXRT_EXAMPLE)
    # CTest reads only the top-level build directory, so example tests need it enabled here.
    enable_testing()
    dxrt_add_example("${DXRT_EXAMPLE}")
endif()

option(DXRT_WITH_PROFILING "Enable runtime profiling instrumentation" OFF)
option(DXRT_PROFILING_CTF "Use CTF binary format instead of plaintext" OFF)

option(DXRT_WITH_TESTS "Build unit and integration tests" OFF)
option(DXRT_WITH_CMAKE_TESTS "Register script-based CMake tests" OFF)

if(DXRT_WITH_TESTS OR DXRT_WITH_CMAKE_TESTS)
    enable_testing()
    add_subdirectory("${DataxRtFramework_SOURCE_DIR}/tests")
    dxrt_copy_compile_commands()
endif()
