# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Fixture project for the Findnoos "download" scenario.

cmake_minimum_required(VERSION 3.31)
project(findnoos_download NONE)

if(NOT DEFINED PROJECT_ROOT OR PROJECT_ROOT STREQUAL "")
    message(FATAL_ERROR "PROJECT_ROOT must be provided to the fixture")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_ROOT}/cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../../common/assertions.cmake")

# Execute the configure-time FetchContent download in Findnoos.cmake.
find_package(noos REQUIRED)

# The download must have produced a usable no-OS source tree.
foreach(_dir drivers include iio util)
    if(NOT IS_DIRECTORY "${NOOS_ROOT}/${_dir}")
        message(FATAL_ERROR
            "no-OS '${_dir}' directory not found under ${NOOS_ROOT}")
    else()
        message(STATUS "Found no-OS ${_dir} directory")
    endif()
endforeach()

if(NOT TARGET noos)
    message(FATAL_ERROR "find_package(noos) did not create the 'noos' target")
endif()