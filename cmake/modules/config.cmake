# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

function(dxrt_configure_header)
    set(_include_dir "${CMAKE_BINARY_DIR}/include")
    set(_out_header  "${_include_dir}/dxrt_config.h")
    set(_template    "${DataxRtFramework_SOURCE_DIR}/cmake/dxrt_config.h.in")

    file(MAKE_DIRECTORY "${_include_dir}")
    configure_file("${_template}" "${_out_header}" @ONLY)
    message(STATUS "[DXRT] Generated config header: ${_out_header}")
endfunction()

# Wires dxrt_config.h into the build so every translation unit receives it
# automatically without an explicit #include.
function(dxrt_propagate_config_header)
    set(_include_dir "${CMAKE_BINARY_DIR}/include")
    set(_out_header  "${_include_dir}/dxrt_config.h")

    if(DXRT_PLATFORM STREQUAL "zephyr")
        zephyr_include_directories("${_include_dir}")
        zephyr_compile_options(-include "${_out_header}")
    else()
        target_include_directories(dxrt_core INTERFACE "${_include_dir}")
        target_compile_options(dxrt_core INTERFACE
            $<$<C_COMPILER_ID:GNU,Clang,AppleClang,ARMClang>:SHELL:-include ${_out_header}>
            $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang,ARMClang>:SHELL:-include ${_out_header}>
        )
    endif()
endfunction()

dxrt_configure_header()
dxrt_propagate_config_header()
