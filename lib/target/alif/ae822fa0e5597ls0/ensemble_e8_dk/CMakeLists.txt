# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# dxrt_flash writes this build's image to its core. flash.sh replaces the whole TOC, so the other
# cores boot the toolkit's stubs; multi-core examples call flash.sh with every image instead.
if(DXRT_TARGET_SUBSYSTEM MATCHES "^rtss_(hp|he)$")
    set(_bin "${CMAKE_BINARY_DIR}/zephyr/zephyr.bin")
    add_custom_target(dxrt_flash
        COMMAND "${CMAKE_CURRENT_LIST_DIR}/scripts/flash.sh" --${CMAKE_MATCH_1} "${_bin}"
        COMMENT "Flashing ${DXRT_TARGET}: ${_bin}"
        USES_TERMINAL
        VERBATIM
    )
    message(STATUS
        "[DXRT::target] Flash target available: cmake --build ${CMAKE_BINARY_DIR} --target dxrt_flash"
    )
endif()
