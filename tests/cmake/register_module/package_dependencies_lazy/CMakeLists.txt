# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Package dependencies are only looked up for modules that some target links:
# Findunlinked_pkg.cmake fails the configure if it is ever called.

cmake_minimum_required(VERSION 3.31)
project(package_dependencies_lazy LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_ROOT}/cmake" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(modules/utils)

set(DXRT_PLATFORM posix)
set(DXRT_TARGET host)

add_library(dxrt_core INTERFACE)

register_module(
    NAME base_module
    SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/base.cpp
    HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/base.hpp
    DEPENDENCIES linked_pkg
)

register_module(
    NAME aggregate_module
    MODULE_DEPENDENCIES base_module
)

register_module(
    NAME unlinked_module
    HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/base.hpp
    DEPENDENCIES unlinked_pkg
)

if(NOT TARGET dxrt::unlinked_module)
    message(FATAL_ERROR "unlinked_module should be registered before its package is looked up")
endif()

# Links base_module only through aggregate_module's alias, so the package of a
# transitively linked module must be found too.
add_executable(package_dependencies_lazy_app main.cpp)
target_link_libraries(package_dependencies_lazy_app PRIVATE dxrt::aggregate_module)
