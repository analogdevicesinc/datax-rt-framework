# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Establish the project source directory before project() initializes the toolchain.
set(DataxRtFramework_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
include("${DataxRtFramework_SOURCE_DIR}/cmake/dxrt_default.cmake")

option(DXRT_WITH_TESTS "Build unit and integration tests" OFF)
option(DXRT_WITH_CMAKE_TESTS "Register script-based CMake tests" OFF)

# Zephyr needs the application directory before the runtime is activated.
dxrt_get(DXRT_PLATFORM)
if(DXRT_PLATFORM STREQUAL "zephyr")
    if(DEFINED DXRT_EXAMPLE AND NOT DXRT_EXAMPLE STREQUAL "")
        get_filename_component(APPLICATION_SOURCE_DIR "${DXRT_EXAMPLE}" ABSOLUTE
            BASE_DIR "${DataxRtFramework_SOURCE_DIR}/examples")
    else()
        set(APPLICATION_SOURCE_DIR "${DataxRtFramework_SOURCE_DIR}/tests")
    endif()
endif()

include("${DataxRtFramework_SOURCE_DIR}/cmake/dxrt_pre_project.cmake")

set(CMAKE_PROJECT_DataxRtFramework_INCLUDE
    "${DataxRtFramework_SOURCE_DIR}/cmake/modules/root_project.cmake")
