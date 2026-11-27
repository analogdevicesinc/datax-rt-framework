# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `components` component: the framework modules.

include_guard(GLOBAL)

# Framework modules
include(modules/modules)

add_library(dxrt_components INTERFACE)
add_library(dxrt::components ALIAS dxrt_components)
target_link_libraries(dxrt_components INTERFACE dxrt_core)
