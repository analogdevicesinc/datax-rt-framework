# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "zephyr" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
set(SNIPPET "dxrt-alif-pdm" CACHE STRING "Zephyr snippets")
if(NOT DATAX_RT_PACKAGE_PATH AND "$ENV{DATAX_RT_PACKAGE_PATH}" STREQUAL "")
    cmake_path(SET DATAX_RT_PACKAGE_PATH NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()
list(APPEND DXRT_REQUIRED_PACKAGE_IDS alif)

if(NOT "$ENV{DATAX_RT_FRAMEWORK_ROOT}" STREQUAL "")
    list(APPEND CMAKE_PREFIX_PATH "$ENV{DATAX_RT_FRAMEWORK_ROOT}")
else()
    list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../..")
endif()
find_package(DataxRtFramework 0.4.0 REQUIRED)

project(e8_mic LANGUAGES C CXX)

target_link_libraries(app PRIVATE dxrt::iio alif::pdm alif::level_sink)

target_sources(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
)

target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)
