# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

add_subdirectory(platforms)
add_subdirectory(core)

target_include_directories(dxrt_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
