# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# No MODULE_DEPENDENCIES on external_node: extra modules load before lib/modules, so the
# dependency would not exist yet. The application links dxrt::external_node itself.
register_module(
    NAME ext_gain_node
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/../algo/gain.c
        ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node.hpp
    INCLUDE_DIRS
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../algo
)
