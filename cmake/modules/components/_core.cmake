# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `core` component: platform layer, dxrt_core, config header and SoC abstractions.

include_guard(GLOBAL)

# Checks that need the compiler and, on Zephyr, the loaded board
include(modules/toolchain)
if(DXRT_PLATFORM STREQUAL "zephyr")
    include(modules/zephyr)
    dxrt_zephyr_check_board()
    dxrt_zephyr_check_modules()
endif()

# Profiling (opt-in)
dxrt_get(DXRT_WITH_PROFILING)
dxrt_get(DXRT_PROFILING_CTF)
if(DXRT_PROFILING_CTF AND NOT DXRT_WITH_PROFILING)
    dxrt_log(FATAL "DXRT_PROFILING_CTF requires DXRT_WITH_PROFILING=ON")
endif()
if(DXRT_WITH_PROFILING)
    include(modules/profiling)
endif()

# Framework library (platforms + core + include root)
add_subdirectory(${DataxRtFramework_SOURCE_DIR}/lib
                ${CMAKE_BINARY_DIR}/lib)

if(NOT TARGET dxrt_core)
    dxrt_log(FATAL
        "dxrt_core target was not created by lib/core. "
        "Check ${DataxRtFramework_SOURCE_DIR}/lib/core/CMakeLists.txt."
    )
endif()

foreach(_package IN LISTS DXRT_PACKAGE_PATHS)
    get_filename_component(_package_parent "${_package}" DIRECTORY)
    target_include_directories(dxrt_core INTERFACE "${_package_parent}")
endforeach()

# dxrt_config.h
include(modules/config)

# lib/target: SoC abstractions. Every package target is added once; the selected SoC directory
# is one of them when the registry lists it. The target's board directory follows its SoC.
block(SCOPE_FOR VARIABLES)
    set(_package_target_selected FALSE)
    foreach(_package_target_path IN LISTS DXRT_PACKAGE_TARGET_PATH)
        cmake_path(GET _package_target_path FILENAME _target_label)
        string(MAKE_C_IDENTIFIER "${_target_label}" _target_id)
        string(MD5 _target_hash "${_package_target_path}")
        string(SUBSTRING "${_target_hash}" 0 8 _target_suffix)
        add_subdirectory(
            "${_package_target_path}"
            "${CMAKE_CURRENT_BINARY_DIR}/lib/package_targets/${_target_id}_${_target_suffix}"
        )
        if(_package_target_path STREQUAL DXRT_SOC_DIR)
            set(_package_target_selected TRUE)
        endif()
    endforeach()
    if(NOT _package_target_selected AND DEFINED DXRT_SOC_DIR AND
       EXISTS "${DXRT_SOC_DIR}/CMakeLists.txt")
        add_subdirectory("${DXRT_SOC_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/lib/target")
    endif()
    # The target's board directory (flash and run targets), after its SoC. A host target's
    # board directory is its SoC directory, which is already added.
    if(DEFINED DXRT_BOARD_DIR AND NOT DXRT_BOARD_DIR STREQUAL DXRT_SOC_DIR AND
       EXISTS "${DXRT_BOARD_DIR}/CMakeLists.txt")
        add_subdirectory("${DXRT_BOARD_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/lib/board")
    endif()
endblock()

add_library(dxrt::core ALIAS dxrt_core)
