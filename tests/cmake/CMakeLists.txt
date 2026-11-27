# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)
project(dxrt_cmake_tests NONE)

include(CTest)

if(DEFINED DataxRtFramework_SOURCE_DIR AND NOT DataxRtFramework_SOURCE_DIR STREQUAL "")
    set(DXRT_CMAKE_TEST_PROJECT_ROOT "${DataxRtFramework_SOURCE_DIR}")
else()
    get_filename_component(DXRT_CMAKE_TEST_PROJECT_ROOT
        "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
endif()

set(DXRT_CMAKE_TEST_BUILD_ROOT "${CMAKE_CURRENT_BINARY_DIR}/cases")
set(DXRT_CMAKE_TEST_PRELUDE
    "${CMAKE_CURRENT_SOURCE_DIR}/common/prelude.cmake")

add_subdirectory(dxrt_get)
add_subdirectory(register_module)
add_subdirectory(noos)
add_subdirectory(package_discovery)
add_subdirectory(extra_targets)
