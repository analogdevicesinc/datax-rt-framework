# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Shared setup for script-mode CMake test scenarios: make the framework's
# modules and the common assertions available. Scenarios can include this when
# they need framework helpers without relying on directory-relative paths.

cmake_minimum_required(VERSION 3.31)

get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_ROOT}/cmake")
include(modules/utils)
include("${CMAKE_CURRENT_LIST_DIR}/assertions.cmake")