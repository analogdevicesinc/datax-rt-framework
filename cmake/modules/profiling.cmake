# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Profiling configuration. Only included by the `core` component when DXRT_WITH_PROFILING is on.

include_guard(GLOBAL)

if(DXRT_PLATFORM_POSIX)
    dxrt_log(FATAL "DXRT_WITH_PROFILING is not supported on POSIX, disable DXRT_WITH_PROFILING")
endif()
set(DXRT_PROFILING_ENABLED ON)
dxrt_log(INFO "Profiling: enabled")

dxrt_get(DXRT_PROFILING_CTF)
if(DXRT_PROFILING_CTF)
    dxrt_log(INFO "Profiling mode: CTF binary")
else()
    dxrt_log(INFO "Profiling mode: plaintext")
endif()

dxrt_get(DXRT_PROFILING_BM_UART_ID)
if(NOT DEFINED DXRT_PROFILING_BM_UART_ID)
    set(DXRT_PROFILING_BM_UART_ID 0)
endif()
if(DXRT_PLATFORM_BM OR DXRT_PLATFORM_NOOS)
    dxrt_log(INFO "Profiling UART ID: ${DXRT_PROFILING_BM_UART_ID}")
endif()

# Multi-core UART turn guard: derive peer rank and peer count from DXRT_PROFILING_PEERS.
# Pass -DDXRT_PROFILING_PEERS="core0;core1;core2" (same value for every core's build).
# The order defines turn order; rank is this core's position in the list.
dxrt_get(DXRT_PROFILING_PEERS)
if(DEFINED DXRT_PROFILING_PEERS)
    list(LENGTH DXRT_PROFILING_PEERS DXRT_PROFILING_UART_NUM_PEERS)
    set(_rank 0)
    set(_found FALSE)
    foreach(_peer IN LISTS DXRT_PROFILING_PEERS)
        if(_peer STREQUAL DXRT_TARGET_SUBSYSTEM)
            set(_found TRUE)
            break()
        endif()
        math(EXPR _rank "${_rank} + 1")
    endforeach()
    if(NOT _found)
        dxrt_log(FATAL
            "DXRT_TARGET_SUBSYSTEM '${DXRT_TARGET_SUBSYSTEM}' not found in DXRT_PROFILING_PEERS '${DXRT_PROFILING_PEERS}'"
        )
    endif()
    set(DXRT_PROFILING_UART_PEER_RANK ${_rank})
    unset(_rank)
    unset(_peer)
    unset(_found)
    dxrt_log(INFO "Profiling UART peers: ${DXRT_PROFILING_PEERS} (this core rank: ${DXRT_PROFILING_UART_PEER_RANK})")
endif()
