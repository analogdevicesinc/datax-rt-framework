# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# maxim-sdk — generic
# Derives DXRT_TOOLCHAIN_HOME and CROSS_COMPILE from ARM_NONE_EABI_DIR or PATH.
# This toolchain targets newlib (no-OS/bare-metal); arm-zephyr-eabi (picolibc) won't link.

if(DEFINED ENV{ARM_NONE_EABI_DIR})
    set(_arm_none_eabi "$ENV{ARM_NONE_EABI_DIR}")
    if(EXISTS "${_arm_none_eabi}/bin/arm-none-eabi-gcc")
        set(DXRT_TOOLCHAIN_HOME "${_arm_none_eabi}" CACHE PATH "arm-none-eabi (newlib) toolchain" FORCE)
        set(CROSS_COMPILE "${_arm_none_eabi}/bin/arm-none-eabi-" CACHE STRING "Compiler binary prefix" FORCE)
        message(STATUS "[DXRT] maxim-sdk: arm-none-eabi (newlib), ${DXRT_TOOLCHAIN_HOME}")
        return()
    endif()
endif()

find_program(_gcc_path arm-none-eabi-gcc)
if(_gcc_path)
    get_filename_component(_gcc_bin "${_gcc_path}" DIRECTORY)
    get_filename_component(_toolchain_home "${_gcc_bin}" DIRECTORY)
    set(DXRT_TOOLCHAIN_HOME "${_toolchain_home}" CACHE PATH "arm-none-eabi (newlib) toolchain" FORCE)
    set(CROSS_COMPILE "${_gcc_bin}/arm-none-eabi-" CACHE STRING "Compiler binary prefix" FORCE)
    message(STATUS "[DXRT] maxim-sdk: arm-none-eabi from PATH, ${DXRT_TOOLCHAIN_HOME}")
else()
    message(FATAL_ERROR "[DXRT] maxim-sdk: arm-none-eabi-gcc not found. Set ARM_NONE_EABI_DIR.")
endif()
