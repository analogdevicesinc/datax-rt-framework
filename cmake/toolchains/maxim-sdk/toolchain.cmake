# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# CMake toolchain file for MAX32690 bare-metal builds (ARM Cortex-M4F).
# Used by the no_os_demo example and any DXRT_PLATFORM=noos CMake-native build.
#
# Inputs, each a CMake variable or an environment variable of the same name:
#   MAXIM_LIBRARIES    (required) Maxim SDK Libraries path
#   ARM_NONE_EABI_DIR  arm-none-eabi (newlib) toolchain root; the PATH is searched otherwise
# The framework resolves and checks them before project() (dxrt_resolve_required_inputs). This file
# also runs for every try_compile(), where only the environment and the variables listed in
# CMAKE_TRY_COMPILE_PLATFORM_VARIABLES below carry over.

foreach(_dxrt_input IN ITEMS MAXIM_LIBRARIES ARM_NONE_EABI_DIR)
    if(NOT ${_dxrt_input} AND DEFINED ENV{${_dxrt_input}})
        set(${_dxrt_input} "$ENV{${_dxrt_input}}")
    endif()
endforeach()
unset(_dxrt_input)

if(NOT MAXIM_LIBRARIES)
    message(FATAL_ERROR
        "[DXRT] maxim-sdk: MAXIM_LIBRARIES is not set. Pass -DMAXIM_LIBRARIES=<path> or export it.")
endif()

list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES MAXIM_LIBRARIES ARM_NONE_EABI_DIR)
list(REMOVE_DUPLICATES CMAKE_TRY_COMPILE_PLATFORM_VARIABLES)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE "STATIC_LIBRARY")

# Locate arm-none-eabi (newlib) cross-compiler.
# arm-zephyr-eabi ships picolibc only and won't link no-OS/MSDK code.
if(ARM_NONE_EABI_DIR)
    set(_arm_none_eabi_bin "${ARM_NONE_EABI_DIR}/bin")
endif()

find_program(CMAKE_C_COMPILER   arm-none-eabi-gcc     HINTS ${_arm_none_eabi_bin})
find_program(CMAKE_CXX_COMPILER arm-none-eabi-g++     HINTS ${_arm_none_eabi_bin})
find_program(CMAKE_ASM_COMPILER arm-none-eabi-gcc     HINTS ${_arm_none_eabi_bin})
find_program(CMAKE_LINKER       arm-none-eabi-ld      HINTS ${_arm_none_eabi_bin})
find_program(CMAKE_SIZE         arm-none-eabi-size    HINTS ${_arm_none_eabi_bin})
find_program(CMAKE_OBJCOPY      arm-none-eabi-objcopy HINTS ${_arm_none_eabi_bin})

if(NOT CMAKE_C_COMPILER)
    message(FATAL_ERROR "[DXRT] maxim-sdk: arm-none-eabi-gcc not found. Set ARM_NONE_EABI_DIR.")
endif()

set(CMAKE_EXECUTABLE_SUFFIX_ASM ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(CMAKE_EXECUTABLE_SUFFIX_CXX ".elf")

# CPU flags — hard-float ABI for APARD32690
set(COMMON_CPU_FLAGS "-mthumb -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16")

# The _INIT variables seed the cache values, so flags the application adds are not overwritten.
# The C++ standard is not set here: the framework requests C++20 through CMAKE_CXX_STANDARD.
set(CMAKE_C_FLAGS_INIT "${COMMON_CPU_FLAGS} -ffunction-sections -fdata-sections -MD")
set(CMAKE_CXX_FLAGS_INIT
    "${COMMON_CPU_FLAGS} -ffunction-sections -fdata-sections -MD -fno-exceptions -fno-rtti")
set(CMAKE_ASM_FLAGS_INIT "${COMMON_CPU_FLAGS} -x assembler-with-cpp")

# Build type flags
set(CMAKE_C_FLAGS_DEBUG_INIT "-Og -g3")
set(CMAKE_CXX_FLAGS_DEBUG_INIT "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE_INIT "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE_INIT "-O3 -DNDEBUG")
set(CMAKE_C_FLAGS_RELWITHDEBINFO_INIT "-O2 -g -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELWITHDEBINFO_INIT "-O2 -g -DNDEBUG")

# Linker flags
# The SoC (TARGET) is the one the framework resolved from DXRT_TARGET (DXRT_SOC). A build that
# uses this file on its own can pass TARGET, or DXRT_TARGET ("board/soc/subsystem"); max32690 is
# the fallback.
if(NOT DEFINED TARGET)
    if(DXRT_SOC)
        set(TARGET "${DXRT_SOC}")
    elseif(DEFINED DXRT_TARGET AND DXRT_TARGET MATCHES "/")
        string(REPLACE "/" ";" _dxrt_target_parts "${DXRT_TARGET}")
        list(GET _dxrt_target_parts 1 TARGET)
    else()
        set(TARGET "max32690")
    endif()
endif()
string(TOUPPER "${TARGET}" _TARGET_UPPER)

set(CMAKE_EXE_LINKER_FLAGS_INIT
    "${COMMON_CPU_FLAGS} -specs=nosys.specs -Wl,--gc-sections,--undefined=_sbrk \
-T${MAXIM_LIBRARIES}/CMSIS/Device/Maxim/${_TARGET_UPPER}/Source/GCC/${TARGET}.ld \
--entry=Reset_Handler")

# Workaround: Ninja's restat can leave a dangling reference to the output on
# link failure ("no rule to make target" on retry). Remove the (partial or
# absent) output on failure so a failed build never leaves a stale/empty .elf
# that downstream tooling could mistake for a real build product, then fail.
if(CMAKE_GENERATOR MATCHES "Ninja")
    set(CMAKE_C_LINK_EXECUTABLE
        "( <CMAKE_C_COMPILER> <FLAGS> <CMAKE_C_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> <LINK_LIBRARIES> ) || ( <CMAKE_COMMAND> -E rm -f <TARGET> && false )"
    )
    set(CMAKE_CXX_LINK_EXECUTABLE
        "( <CMAKE_CXX_COMPILER> <FLAGS> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> <OBJECTS> -o <TARGET> <LINK_LIBRARIES> ) || ( <CMAKE_COMMAND> -E rm -f <TARGET> && false )"
    )
endif()
