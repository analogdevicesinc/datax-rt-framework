# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# An empty MERGE still defines its result, so callers can iterate it without a guard.
include("${DXRT_CMAKE_TEST_PRELUDE}")

dxrt_get(result VAR DXRT_TEST_MISSING MERGE)
if(NOT DEFINED result)
    message(FATAL_ERROR "an empty merge must define the result")
endif()
assert_equal("${result}" "" "empty merge")
