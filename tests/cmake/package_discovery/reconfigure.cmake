# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

file(MAKE_DIRECTORY "${CASE_DIR}/source")
file(WRITE "${CASE_DIR}/source/CMakeLists.txt" [=[
cmake_minimum_required(VERSION 3.31)
list(APPEND CMAKE_MODULE_PATH "${FRAMEWORK_ROOT}/cmake")
if(ORDER STREQUAL "after")
    project(reconfigure NONE)
endif()
find_package(DataxRtFramework 0.4.0 REQUIRED COMPONENTS atl)
get_property(state GLOBAL PROPERTY DXRT_LIFECYCLE_STATE)
if(ORDER STREQUAL "before")
    if(NOT state STREQUAL "PRE_PROJECT_RESOLVED")
        message(FATAL_ERROR "Expected pre-project initialization, got '${state}'")
    endif()
    project(reconfigure NONE)
elseif(state STREQUAL "PRE_PROJECT_RESOLVED")
    message(FATAL_ERROR "An actual project() call was mistaken for a cached project name")
endif()
]=])

set(fresh --fresh)
foreach(pass RANGE 1 2)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" ${fresh}
            -S "${CASE_DIR}/source" -B "${CASE_DIR}/build"
            "-DDataxRtFramework_DIR=${FRAMEWORK_ROOT}/cmake"
            "-DFRAMEWORK_ROOT=${FRAMEWORK_ROOT}"
            "-DORDER=${ORDER}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE error
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR
            "Configure ${pass}, find_package ${ORDER} project() failed:\n${output}\n${error}")
    endif()
    set(fresh)
endforeach()
