# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# noos_target.cmake - derive no-OS build variables from a DXRT target
# ==============================================================================
#
# no-OS's top-level CMakeLists.txt expects three variables describing the target:
#   PLATFORM   - the vendor platform family (e.g. "maxim")
#   TARGET     - the SoC name             (e.g. "max32690")
#   TARGET_NUM - the numeric SoC id       (e.g. "32690")
#
# These map directly onto the DXRT target model:
#   PLATFORM   <- DXRT_COMPAT_FAMILY (from soc.yaml "family")
#   TARGET     <- DXRT_SOC           (middle segment of DXRT_TARGET)
#   TARGET_NUM <- the digits of the SoC name
#
# dxrt_noos_derive_target() centralizes that mapping so it is testable in
# isolation (see tests/cmake/noos/derive_target) rather than hardcoded.
#
# Usage:
#   dxrt_noos_derive_target("${DXRT_SOC}" "${DXRT_COMPAT_FAMILY}"
#       out_platform out_target out_num)

function(dxrt_noos_derive_target soc family out_platform out_target out_num)
    # Fallbacks keep a bare `find_package(noos)` working when the DXRT target
    # resolver has not populated these (e.g. minimal standalone fixtures).
    if(family STREQUAL "")
        set(family "maxim")
    endif()
    if(soc STREQUAL "")
        set(soc "max32690")
    endif()

    # TARGET_NUM is the numeric portion of the SoC name (max32690 -> 32690).
    string(REGEX REPLACE "[^0-9]" "" _num "${soc}")

    set(${out_platform} "${family}" PARENT_SCOPE)
    set(${out_target} "${soc}" PARENT_SCOPE)
    set(${out_num} "${_num}" PARENT_SCOPE)
endfunction()
