# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

file(MAKE_DIRECTORY "${CASE_DIR}/source")
file(WRITE "${CASE_DIR}/source/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.31)
project(package_discovery NONE)
set(DATAX_RT_FRAMEWORK_ROOT "${CMAKE_BINARY_DIR}/stale-normal-variable")
set(DataxRtFramework_SOURCE_DIR "${CMAKE_BINARY_DIR}/stale-source-variable")
find_package(DataxRtFramework 0.4.0 REQUIRED COMPONENTS atl)
file(REAL_PATH "${DataxRtFramework_SOURCE_DIR}" actual_root)
file(REAL_PATH "${EXPECTED_ROOT}" expected_root)
if(NOT actual_root STREQUAL expected_root)
    message(FATAL_ERROR "Loaded '${actual_root}' instead of '${expected_root}'")
endif()
if(NOT "$CACHE{DATAX_RT_FRAMEWORK_ROOT}" STREQUAL "${LEGACY_ROOT}")
    message(FATAL_ERROR "The package rewrote the legacy workspace root cache")
endif()
find_package(DataxRtFramework 0.4.0 REQUIRED COMPONENTS atl)
set(DXRT_PLATFORM posix)
find_package(DataxRtFramework 0.4.0 REQUIRED COMPONENTS platform)
file(REAL_PATH "${DataxRtFramework_SOURCE_DIR}" reloaded_root)
if(NOT reloaded_root STREQUAL expected_root)
    message(FATAL_ERROR "Incremental component loading changed the source directory")
endif()
if(NOT TARGET dxrt::atl)
    message(FATAL_ERROR "The selected framework did not provide dxrt::atl")
endif()
]=])

# A stale workspace root must not redirect a package located by standard CMake.
set(ENV{DATAX_RT_FRAMEWORK_ROOT} "${CASE_DIR}/stale-workspace")
unset(ENV{DataxRtFramework_DIR})
unset(ENV{DataxRtFramework_ROOT})
unset(ENV{CMAKE_PREFIX_PATH})
set(discovery_args)
if(ROUTE STREQUAL "prefix")
    set(ENV{CMAKE_PREFIX_PATH} "${FRAMEWORK_ROOT}/cmake")
elseif(ROUTE STREQUAL "directory")
    list(APPEND discovery_args
        "-DDataxRtFramework_DIR=${FRAMEWORK_ROOT}/cmake"
        "-DDataxRtFramework_ROOT=${CASE_DIR}/unrelated-prefix")
elseif(ROUTE STREQUAL "root")
    list(APPEND discovery_args "-DDataxRtFramework_ROOT=${FRAMEWORK_ROOT}")
elseif(ROUTE STREQUAL "environment_root")
    set(ENV{DataxRtFramework_ROOT} "${FRAMEWORK_ROOT}")
else()
    message(FATAL_ERROR "Unknown discovery route: ${ROUTE}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" --fresh
        -S "${CASE_DIR}/source" -B "${CASE_DIR}/build"
        "-DEXPECTED_ROOT=${FRAMEWORK_ROOT}"
        "-DDATAX_RT_FRAMEWORK_ROOT=${CASE_DIR}/stale-cache"
        "-DLEGACY_ROOT=${CASE_DIR}/stale-cache"
        -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF
        -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF
        ${discovery_args}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Package discovery (${ROUTE}) failed:\n${output}\n${error}")
endif()
