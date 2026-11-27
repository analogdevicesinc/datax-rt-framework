# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Runs at the end of project(DataxRtFramework) in the framework's own build, through
# CMAKE_PROJECT_DataxRtFramework_INCLUDE, before the continuation loads the framework.

# The redirect has to exist before any add_subdirectory() can call find_package().
include("${CMAKE_CURRENT_LIST_DIR}/self_find_package.cmake")

# Set here rather than before project(): Zephyr creates its targets while the application is
# being set up and already passes the standard to the compiler, so a variable that exists earlier
# makes CMake add a second -std flag to them. Targets created from here on, the framework
# libraries first, are the ones that should inherit it.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
