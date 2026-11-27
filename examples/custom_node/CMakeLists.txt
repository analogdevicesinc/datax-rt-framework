# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")
find_package(DataxRtFramework 0.4 CONFIG REQUIRED COMPONENTS core components testing)

project(custom_node LANGUAGES CXX C)

register_module(
    NAME moving_average
    SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/moving_average_node.cpp
    HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/src/moving_average_node.hpp
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/src
)

add_executable(app src/main.cpp)
target_link_libraries(app PRIVATE dxrt::moving_average dxrt::counter)

enable_testing()
add_executable(moving_average_tests tests/moving_average_node_test.cpp)
target_link_libraries(moving_average_tests PRIVATE dxrt::moving_average dxrt::testing)
dxrt_discover_tests(moving_average_tests TEST_TIMEOUT 10)
add_test(NAME custom_node_smoke COMMAND app)
set_tests_properties(custom_node_smoke PROPERTIES TIMEOUT 10)
