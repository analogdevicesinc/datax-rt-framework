# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)
project(module_dependencies_skip LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_ROOT}/cmake")
include(modules/utils)

set(DXRT_PLATFORM posix)
set(DXRT_TARGET host)

add_library(dxrt_core INTERFACE)

register_module(
    NAME base_module
    SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/base.cpp
    HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/base.hpp
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAME child_module
    SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/child.cpp
    HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/child.hpp
    MODULE_DEPENDENCIES base_module
)

register_module(
    NAME aggregate_module
    MODULE_DEPENDENCIES child_module
)

if(TARGET dxrt::child_module)
    message(FATAL_ERROR "child_module should be skipped when base_module is incompatible")
endif()

if(TARGET dxrt::aggregate_module)
    message(FATAL_ERROR "aggregate_module should be skipped when child_module is unavailable")
endif()

get_property(_skipped GLOBAL PROPERTY DXRT_COMPAT_SKIPPED)
list(JOIN _skipped "|" _skipped_text)
if(_skipped_text STREQUAL "")
    message(FATAL_ERROR "Expected skip entries for module dependency test")
endif()
string(FIND "${_skipped_text}" "child_module:module dependency base_module unavailable" _skip_match)
if(_skip_match EQUAL -1)
    message(FATAL_ERROR "child_module skip reason should mention unavailable base_module")
endif()
string(FIND "${_skipped_text}" "aggregate_module:module dependency child_module unavailable" _aggregate_skip_match)
if(_aggregate_skip_match EQUAL -1)
    message(FATAL_ERROR "aggregate_module skip reason should mention unavailable child_module")
endif()