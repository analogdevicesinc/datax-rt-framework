# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# TBD separate based on platform to include less files
# TBD generate docs for desired namespaces
# TBD check compile_commands

file(GLOB_RECURSE DXRT_CORE_INCLUDES
        "${CMAKE_CURRENT_SOURCE_DIR}/*.hpp")

file(GLOB_RECURSE DXRT_CORE_SOURCES
        "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

add_library(dxrt_core INTERFACE)
target_compile_features(dxrt_core INTERFACE cxx_std_20)
target_link_libraries(dxrt_core INTERFACE atl)
target_sources(dxrt_core INTERFACE ${DXRT_CORE_SOURCES})
target_sources(dxrt_core PUBLIC
    FILE_SET core_headers
    TYPE HEADERS
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    FILES ${DXRT_CORE_INCLUDES}
)

# ------------------------------------------------------------------------------
# Compiler Warnings
# ------------------------------------------------------------------------------
target_compile_options(dxrt_core INTERFACE
    -Wall
    -Wextra
    -Wshadow
    -Wdouble-promotion
    -Wformat=2
    -Wunused
    -Wno-unused-parameter
    -Wimplicit-fallthrough
    -Wswitch
    $<$<COMPILE_LANGUAGE:CXX>:
        -Wnon-virtual-dtor
        -Woverloaded-virtual
        -Wextra-semi
    >
    $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<CXX_COMPILER_ID:GNU>>:
        -Wlogical-op
        -Wduplicated-cond
        -Wduplicated-branches
        -Wsuggest-override
    >
)

# Stricter warnings that conflict with Zephyr headers
if(NOT DXRT_PLATFORM STREQUAL "zephyr")
    target_compile_options(dxrt_core INTERFACE
        -Wpedantic
        -Wconversion
        -Wsign-conversion
        -Wundef
        -Wcast-align
        -Wold-style-cast
        -Wnull-dereference
        -Wzero-as-null-pointer-constant
        -Wcast-qual
        $<$<CXX_COMPILER_ID:GNU>:
            -Wuseless-cast
        >
    )
endif()

option(DXRT_WERROR "Treat warnings as errors" OFF)
if(DXRT_WERROR)
    target_compile_options(dxrt_core INTERFACE -Werror)
    # Zephyr adds GCC-specific flags (e.g. --param=min-pagesize=0) that clang
    # ignores; suppress the resulting warning so -Werror doesn't reject them.
    target_compile_options(dxrt_core INTERFACE
        $<$<CXX_COMPILER_ID:Clang>:-Wno-unused-command-line-argument>
    )
endif()
