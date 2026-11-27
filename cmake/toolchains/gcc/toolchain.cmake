# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Build/target architectures and the optional prefix come from the resolver, including in probes.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES
    DXRT_ARCH DXRT_BUILD_ARCH DXRT_TOOLCHAIN_PREFIX)
list(REMOVE_DUPLICATES CMAKE_TRY_COMPILE_PLATFORM_VARIABLES)

if(NOT DXRT_ARCH OR NOT DXRT_BUILD_ARCH)
    message(FATAL_ERROR "[DXRT] gcc: DXRT_ARCH and DXRT_BUILD_ARCH must be resolved before project().")
endif()
if(NOT DXRT_ARCH STREQUAL DXRT_BUILD_ARCH)
    if(NOT DXRT_TOOLCHAIN_PREFIX)
        message(FATAL_ERROR
            "[DXRT] No default cross-compiler triplet for '${DXRT_TARGET}' "
            "(${DXRT_BUILD_ARCH} to ${DXRT_ARCH}). Supply CMAKE_TOOLCHAIN_FILE or "
            "CMAKE_C_COMPILER/CMAKE_CXX_COMPILER before project(), or declare a default "
            "triplet in soc.yaml.")
    endif()
    set(CMAKE_SYSTEM_NAME Linux)
    set(CMAKE_SYSTEM_PROCESSOR "${DXRT_ARCH}")
endif()

find_program(CMAKE_C_COMPILER NAMES "${DXRT_TOOLCHAIN_PREFIX}gcc" REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES "${DXRT_TOOLCHAIN_PREFIX}g++" REQUIRED)
