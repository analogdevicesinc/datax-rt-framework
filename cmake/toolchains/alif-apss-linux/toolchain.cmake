# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause
#
# CMake toolchain file for Linux userspace on the Alif Ensemble APSS (Cortex-A32, musl, hard
# float). Compiles with Clang and links with LLD against the target sysroot of Alif's
# APSS SDK (the Yocto SDK's own gcc isn't needed). Binaries are static: the Tiny Linux rootfs has
# musl but no libstdc++ or libgcc_s. Selected for DXRT_PLATFORM=posix on the APSS by soc.yaml.
#
# Required environment: ALIF_APSS_SYSROOT, the SDK's sysroots/cortexa32hf-neon-poky-linux-musleabi

if(NOT DEFINED ENV{ALIF_APSS_SYSROOT})
    message(FATAL_ERROR "[DXRT] alif-apss-linux: ALIF_APSS_SYSROOT environment variable is not set.")
endif()

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_SYSROOT "$ENV{ALIF_APSS_SYSROOT}")

set(_dxrt_triple arm-poky-linux-musleabi)

if(DEFINED ENV{DXRT_LLVM_BIN} AND NOT "$ENV{DXRT_LLVM_BIN}" STREQUAL "")
    find_program(CMAKE_C_COMPILER   NAMES clang PATHS "$ENV{DXRT_LLVM_BIN}" NO_DEFAULT_PATH)
    find_program(CMAKE_CXX_COMPILER NAMES clang++ PATHS "$ENV{DXRT_LLVM_BIN}" NO_DEFAULT_PATH)
    find_program(_dxrt_lld          NAMES ld.lld PATHS "$ENV{DXRT_LLVM_BIN}" NO_DEFAULT_PATH)
else()
    find_program(CMAKE_C_COMPILER   NAMES clang-23 clang)
    find_program(CMAKE_CXX_COMPILER NAMES clang++-23 clang++)
    find_program(_dxrt_lld          NAMES ld.lld-23 ld.lld)
endif()
if(NOT CMAKE_C_COMPILER OR NOT CMAKE_CXX_COMPILER OR NOT _dxrt_lld)
    message(FATAL_ERROR
        "[DXRT] alif-apss-linux: clang, clang++ or ld.lld not found. "
        "Check DXRT_LLVM_BIN or run cim install toolchains in the workspace.")
endif()
set(CMAKE_C_COMPILER_TARGET   ${_dxrt_triple})
set(CMAKE_CXX_COMPILER_TARGET ${_dxrt_triple})

# Clang doesn't detect the sysroot's gcc installation (crtbegin.o, libgcc, libstdc++ headers) by
# itself: point it at the one there is
file(GLOB _dxrt_gcc_dir LIST_DIRECTORIES true "${CMAKE_SYSROOT}/usr/lib/${_dxrt_triple}/*")

set(_dxrt_flags
    "-mcpu=cortex-a32 -mfpu=neon-fp-armv8 -mfloat-abi=hard --gcc-install-dir=${_dxrt_gcc_dir}")
string(APPEND _dxrt_flags " -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_INIT   "${_dxrt_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_dxrt_flags}")
# The POSIX C++ flags minus -ffreestanding: Linux is hosted, and clang doesn't treat main() as
# special when freestanding (it gets C++ mangling)
set(DXRT_POSIX_CXX_FLAGS "-nostdinc++ -fno-rtti -fno-exceptions"
    CACHE STRING "C++ flags added to POSIX builds")
# Every file in the rootfs comes out of a ~0.7 MB MRAM budget
set(CMAKE_EXE_LINKER_FLAGS_INIT "--ld-path=${_dxrt_lld} -static -Wl,--gc-sections")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

unset(_dxrt_triple)
unset(_dxrt_gcc_dir)
unset(_dxrt_gcc_count)
unset(_dxrt_flags)
