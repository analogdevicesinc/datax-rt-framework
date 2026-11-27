# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

file(GLOB ATL_INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp")
file(GLOB ATL_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_library(atl INTERFACE)
target_compile_features(atl INTERFACE cxx_std_20)
target_include_directories(atl INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_sources(atl INTERFACE ${ATL_SOURCES})
target_sources(atl PUBLIC
    FILE_SET atl_headers
    TYPE HEADERS
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/.."
    FILES ${ATL_INCLUDES}
)

option(ATL_USE_PCH "Use precompiled headers" ON)

# xt-clang (Cadence RJ-2025.5 and RJ-2026.6, clang 15 and 19) miscompiles a binary
# precompiled header built from atl.hpp: deserializing the PCH confuses a
# constructor's parent record and trips on internal assertion
# TODO(xtensa): remove once the xt-clang toolchain is updated with the fix.
# This directory can be added before project(), when CMAKE_CXX_COMPILER is not
# known yet, so the compiler is checked once the top-level directory is done.
function(_atl_apply_pch)
    if(CMAKE_CXX_COMPILER MATCHES "xt-clang")
        message(STATUS "ATL: disabling precompiled headers on xt-clang (compiler PCH bug)")
        return()
    endif()
    target_precompile_headers(atl INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:${CMAKE_CURRENT_FUNCTION_LIST_DIR}/atl.hpp>")
endfunction()

if(ATL_USE_PCH)
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _atl_apply_pch)
endif()
