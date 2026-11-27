# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# arm-none-eabi — target (CMAKE_TOOLCHAIN_FILE for bm)
# Activates compilers from CROSS_COMPILE resolved by generic.cmake.

set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# CMake reloads CMAKE_TOOLCHAIN_FILE independently during compiler detection;
# re-include generic.cmake to keep this file self-contained.
if(NOT DEFINED CROSS_COMPILE)
    include("${CMAKE_CURRENT_LIST_DIR}/generic.cmake")
endif()

find_program(CMAKE_C_COMPILER   "${CROSS_COMPILE}gcc")
find_program(CMAKE_CXX_COMPILER "${CROSS_COMPILE}g++")
find_program(CMAKE_ASM_COMPILER "${CROSS_COMPILE}gcc")

if(CMAKE_C_COMPILER STREQUAL "CMAKE_C_COMPILER-NOTFOUND")
    message(FATAL_ERROR
        "[DXRT] arm-none-eabi C compiler not found: ${CROSS_COMPILE}gcc\n"
        "  Check CROSS_COMPILE or your toolchain installation."
    )
endif()

set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
