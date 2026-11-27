# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# MERGE collects every source instead of stopping at the first. It is scope-major: all names of the
# normal scope, then the cache, then the environment.
include("${DXRT_CMAKE_TEST_PRELUDE}")

set(DXRT_TEST_A "a_cache" CACHE INTERNAL "")
set(ENV{DXRT_TEST_B} "b_env")
set(DXRT_TEST_A "a_normal")
set(DXRT_TEST_B "b_normal")

dxrt_get(result VAR DXRT_TEST_A DXRT_TEST_B MERGE)
assert_list_equal(result "a_normal;b_normal;a_cache;b_env" "merge order")
