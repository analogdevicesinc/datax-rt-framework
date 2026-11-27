# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# xt-clang — target (CMAKE_TOOLCHAIN_FILE for bm)
# Activates compilers from DXRT_TOOLCHAIN_HOME resolved by generic.cmake.

set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR xtensa)

# CMake reloads CMAKE_TOOLCHAIN_FILE independently; keep this file self-contained.
if(NOT DEFINED DXRT_TOOLCHAIN_HOME)
    include("${CMAKE_CURRENT_LIST_DIR}/generic.cmake")
endif()

set(_xt_bin "${DXRT_TOOLCHAIN_HOME}/bin")

find_program(CMAKE_C_COMPILER   "xt-clang"   PATHS "${_xt_bin}" NO_DEFAULT_PATH)
find_program(CMAKE_CXX_COMPILER "xt-clang++" PATHS "${_xt_bin}" NO_DEFAULT_PATH)
find_program(CMAKE_ASM_COMPILER "xt-clang"   PATHS "${_xt_bin}" NO_DEFAULT_PATH)

if(CMAKE_C_COMPILER STREQUAL "CMAKE_C_COMPILER-NOTFOUND")
    message(FATAL_ERROR
        "[DXRT] xt-clang not found in ${_xt_bin}\n"
        "  Check XTENSA_TOOLCHAIN_PATH and TOOLCHAIN_VER environment variables."
    )
endif()

set(CMAKE_ASM_COMPILER_ID "GNU")  # xt-clang assembler is GNU-compatible; skip auto-detection

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

unset(_xt_bin)
