# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `atl` component. It needs no platform, target or toolchain.

include_guard(GLOBAL)

add_subdirectory("${DataxRtFramework_SOURCE_DIR}/lib/atl" "${CMAKE_BINARY_DIR}/lib/atl")
add_library(dxrt::atl ALIAS atl)
