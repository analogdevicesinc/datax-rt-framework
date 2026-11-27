# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Loads the `testing` component: the test support targets of modules/testing.cmake.

include_guard(GLOBAL)

include(modules/testing)
dxrt_test_add_support()
