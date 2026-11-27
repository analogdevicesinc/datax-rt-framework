# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# The framework selects the toolchain from the target before project() (cmake/dxrt_activation.cmake);
# an explicit CMAKE_TOOLCHAIN_FILE or ZEPHYR_TOOLCHAIN_VARIANT overrides it. This module runs after
# project(): it resolves the toolchain's required inputs once more, which is a no-op after a
# pre-project activation and the only check for a supported late call, and then checks that the
# active compiler matches what the target's soc.yaml declares.

include_guard(GLOBAL)
include(modules/toolchain_resolution)

function(_dxrt_toolchain_hint out_var)
    set(_tc_dir "${DataxRtFramework_SOURCE_DIR}/cmake/toolchains/${DXRT_TOOLCHAIN_VARIANT}")
    set(_hint "Select it before project(), e.g. with a preset \"toolchainFile\" or "
        "-DCMAKE_TOOLCHAIN_FILE=<file>.")
    if(EXISTS "${_tc_dir}/target.cmake")
        set(_hint "Pass -DCMAKE_TOOLCHAIN_FILE=${_tc_dir}/target.cmake (or set it as the "
            "preset \"toolchainFile\").")
    endif()
    string(JOIN "" _hint ${_hint})
    set(${out_var} "${_hint}" PARENT_SCOPE)
endfunction()

function(dxrt_validate_active_compiler)
    # Zephyr owns toolchain selection and rejects toolchains that cannot build the board, so a
    # different variant (e.g. gnuarmemb instead of the SDK) is the application's choice. The
    # soc.yaml-declared variant's env vars only apply when that variant is actually in use.
    if(DXRT_PLATFORM STREQUAL "zephyr")
        if(DEFINED ZEPHYR_TOOLCHAIN_VARIANT
                AND NOT ZEPHYR_TOOLCHAIN_VARIANT STREQUAL DXRT_TOOLCHAIN_VARIANT)
            dxrt_log(WARNING
                "Target '${DXRT_TARGET}' declares ZEPHYR_TOOLCHAIN_VARIANT="
                "'${DXRT_TOOLCHAIN_VARIANT}' (soc.yaml), but Zephyr was configured with "
                "'${ZEPHYR_TOOLCHAIN_VARIANT}'. Set it in the preset or environment before "
                "find_package(Zephyr) unless the alternative is intended."
            )
            return()
        endif()
    endif()

    if(DXRT_PLATFORM STREQUAL "zephyr")
        return()
    endif()

    # Compiler validation is unavailable when the application uses project(... LANGUAGES NONE).
    if(NOT CMAKE_C_COMPILER_LOADED AND NOT CMAKE_CXX_COMPILER_LOADED)
        return()
    endif()

    if(CMAKE_CXX_COMPILER_LOADED)
        set(_compiler "${CMAKE_CXX_COMPILER}")
        set(_compiler_id "${CMAKE_CXX_COMPILER_ID}")
    else()
        set(_compiler "${CMAKE_C_COMPILER}")
        set(_compiler_id "${CMAKE_C_COMPILER_ID}")
    endif()
    get_filename_component(_compiler_name "${_compiler}" NAME)

    set(_mismatch "")
    if(DXRT_TOOLCHAIN_VARIANT STREQUAL "host-gcc")
        # Clang is accepted too: the host build only needs a native GNU-compatible compiler.
        if(CMAKE_CROSSCOMPILING OR NOT _compiler_id MATCHES "^(GNU|Clang|AppleClang)$")
            set(_mismatch "a native GNU or Clang compiler")
        endif()
    elseif(DXRT_TOOLCHAIN_VARIANT STREQUAL "arm-none-eabi" OR DXRT_TOOLCHAIN_VARIANT STREQUAL "maxim-sdk")
        if(NOT _compiler_name MATCHES "^arm-none-eabi-" OR NOT CMAKE_SYSTEM_NAME STREQUAL "Generic")
            set(_mismatch "arm-none-eabi-gcc/g++ with CMAKE_SYSTEM_NAME=Generic")
        endif()
    elseif(DXRT_TOOLCHAIN_VARIANT STREQUAL "xt-clang")
        if(NOT _compiler_name MATCHES "^xt-clang")
            set(_mismatch "xt-clang/xt-clang++")
        endif()
    else()
        dxrt_log(INFO "No compiler check for toolchain variant '${DXRT_TOOLCHAIN_VARIANT}'")
    endif()

    # macOS reports arm64 and amd64 where Linux reports aarch64 and x86_64.
    set(_system_processor "${CMAKE_SYSTEM_PROCESSOR}")
    if(_system_processor STREQUAL "arm64")
        set(_system_processor "aarch64")
    elseif(_system_processor STREQUAL "amd64" OR _system_processor STREQUAL "AMD64")
        set(_system_processor "x86_64")
    endif()

    if(NOT _mismatch AND DXRT_ARCH AND NOT DXRT_ARCH STREQUAL "native"
            AND NOT _system_processor STREQUAL DXRT_ARCH)
        set(_mismatch "CMAKE_SYSTEM_PROCESSOR=${DXRT_ARCH}")
    endif()

    if(_mismatch)
        _dxrt_toolchain_hint(_hint)
        dxrt_log(FATAL
            "Target '${DXRT_TARGET}' on platform '${DXRT_PLATFORM}' needs toolchain "
            "'${DXRT_TOOLCHAIN_VARIANT}' (soc.yaml): expected ${_mismatch}, got "
            "${_compiler_name} (${_compiler_id}), CMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME}, "
            "CMAKE_SYSTEM_PROCESSOR=${CMAKE_SYSTEM_PROCESSOR}.\n  ${_hint}"
        )
    endif()
endfunction()

dxrt_resolve_required_inputs(VARIANT "${DXRT_TOOLCHAIN_VARIANT}"
    INPUTS ${DXRT_TOOLCHAIN_ENV_REQUIRED})
dxrt_validate_active_compiler()
dxrt_log(INFO "Toolchain: ${DXRT_TOOLCHAIN_VARIANT}")

# Host builds compile like the embedded targets: freestanding, without RTTI or exceptions, and
# without the C++ standard library headers, so std:: use is rejected on the host as well. The
# flags are a default in front of the application's own CMAKE_CXX_FLAGS; set
# DXRT_POSIX_CXX_FLAGS (empty to disable) to replace them.
if(DXRT_PLATFORM STREQUAL "posix")
    set(_dxrt_posix_cxx_flags "-nostdinc++ -fno-rtti -fno-exceptions")
    # Clang does not treat main() as the entry point under -ffreestanding and mangles it, so the
    # hosted link then fails with an undefined _main. Only GCC keeps -ffreestanding.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        set(_dxrt_posix_cxx_flags "-ffreestanding ${_dxrt_posix_cxx_flags}")
    endif()
    set(DXRT_POSIX_CXX_FLAGS "${_dxrt_posix_cxx_flags}"
        CACHE STRING "C++ flags added to POSIX builds")
    if(DXRT_POSIX_CXX_FLAGS)
        string(STRIP "${DXRT_POSIX_CXX_FLAGS} ${CMAKE_CXX_FLAGS}" CMAKE_CXX_FLAGS)
    endif()
endif()
