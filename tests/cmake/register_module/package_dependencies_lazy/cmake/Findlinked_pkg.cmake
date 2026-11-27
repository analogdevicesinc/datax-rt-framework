# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

add_library(linked_pkg INTERFACE)
target_compile_definitions(linked_pkg INTERFACE DXRT_LINKED_PKG=1)
set(linked_pkg_FOUND TRUE)
