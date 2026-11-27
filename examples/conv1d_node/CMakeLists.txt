# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
find_package(DataxRtFramework 0.4.0 REQUIRED)

project(conv1d_node LANGUAGES CXX C)

register_module(
    NAME mosaic_conv1d
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he/rtss_he.c
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he/rtss_he.h
    MODULE_DEPENDENCIES
        external_node
)

# Zephyr creates the app target itself
if(DXRT_PLATFORM STREQUAL "zephyr")
    target_sources(app PRIVATE main.cpp)
else()
    add_executable(app main.cpp)
    enable_testing()
    add_test(NAME conv1d_golden COMMAND app)
endif()

target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he)

target_link_libraries(app PRIVATE
    dxrt::counter
    dxrt::external_node
    dxrt::mosaic_conv1d
)
