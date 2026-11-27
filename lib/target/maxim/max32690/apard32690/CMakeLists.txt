# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

dxrt_get(ZEPHYR_SDK_DIR)

# The Zephyr SDK hosttools layout depends on the host: Linux unpacks to
# hosttools/sysroots/<arch>-pokysdk-linux/usr, macOS ships hosttools/opt/openocd.
file(GLOB _openocd_candidates
    "${ZEPHYR_SDK_DIR}/hosttools/sysroots/*-pokysdk-linux/usr/bin/openocd"
    "${ZEPHYR_SDK_DIR}/hosttools/opt/openocd/bin/openocd"
)
set(_openocd "")
set(_openocd_scripts "")
foreach(_candidate IN LISTS _openocd_candidates)
    cmake_path(GET _candidate PARENT_PATH _bin_dir)
    cmake_path(GET _bin_dir PARENT_PATH _prefix_dir)
    if(IS_DIRECTORY "${_prefix_dir}/share/openocd/scripts")
        set(_openocd "${_candidate}")
        set(_openocd_scripts "${_prefix_dir}/share/openocd/scripts")
        break()
    endif()
endforeach()

if(NOT EXISTS "${_openocd}" OR NOT IS_DIRECTORY "${_openocd_scripts}")
    message(STATUS
        "[DXRT::target] OpenOCD not found under ZEPHYR_SDK_DIR='${ZEPHYR_SDK_DIR}'; "
        "skipping flash target setup."
    )
    return()
endif()

if(DXRT_PLATFORM STREQUAL "zephyr")
    set(_flash_image_path "${CMAKE_BINARY_DIR}/zephyr/zephyr.hex")
elseif(DXRT_PLATFORM STREQUAL "noos")
    if(DEFINED DXRT_EXAMPLE AND NOT _DXRT_EXTERNAL_USAGE)
        set(_flash_image_path "${CMAKE_BINARY_DIR}/examples/${DXRT_EXAMPLE}/${DXRT_EXAMPLE}.elf")
    else()
        set(_flash_image_path "${CMAKE_BINARY_DIR}/app.elf")
    endif()
else()
    message(FATAL_ERROR
        "[DXRT::target] No default flash image for DXRT_PLATFORM='${DXRT_PLATFORM}'. Skipping flash target setup."
    )
    return()
endif()


add_custom_target(flash_max32
    COMMAND "${_openocd}"
        -s "${_openocd_scripts}"
        -f "interface/cmsis-dap.cfg"
        -f "target/max32690.cfg"
        -c "program ${_flash_image_path} verify reset exit"
    COMMENT "Flashing ${DXRT_TARGET} via OpenOCD: ${_flash_image_path}"
    VERBATIM
)
add_custom_target(dxrt_flash DEPENDS flash_max32)
message(STATUS
    "[DXRT::target] Flash target available: "
    "cmake --build ${CMAKE_BINARY_DIR} --target flash_max32"
    " or cmake --build ${CMAKE_BINARY_DIR} --target dxrt_flash"
)
