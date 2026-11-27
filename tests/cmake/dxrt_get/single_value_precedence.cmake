# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Single-value resolution returns the first non-empty source, and reports which one won:
# normal > cache > environment > DEFAULT. Each step below removes the winner of the previous one.
include("${DXRT_CMAKE_TEST_PRELUDE}")

set(DXRT_TEST_VALUE "cache" CACHE INTERNAL "")
set(ENV{DXRT_TEST_VALUE} "environment")
set(DXRT_TEST_VALUE "normal")

dxrt_get(result VAR DXRT_TEST_VALUE SOURCE_VAR source)
assert_equal("${result}" "normal" "normal variable")
assert_equal("${source}" "normal" "normal variable source")

# CMake also shows a cache entry as a normal variable, so equal values mean "from the cache".
set(DXRT_TEST_VALUE "cache")
dxrt_get(result VAR DXRT_TEST_VALUE SOURCE_VAR source)
assert_equal("${source}" "cache" "normal variable equal to the cache entry")

unset(DXRT_TEST_VALUE)
dxrt_get(result VAR DXRT_TEST_VALUE SOURCE_VAR source)
assert_equal("${result}" "cache" "cache entry")
assert_equal("${source}" "cache" "cache entry source")

unset(DXRT_TEST_VALUE CACHE)
dxrt_get(result VAR DXRT_TEST_VALUE SOURCE_VAR source)
assert_equal("${result}" "environment" "environment variable")
assert_equal("${source}" "environment" "environment variable source")
# The environment is a per-run input, so a persisted copy would outlive the variable.
if(DEFINED CACHE{DXRT_TEST_VALUE})
    message(FATAL_ERROR "the environment value must not be written to the cache")
endif()

unset(ENV{DXRT_TEST_VALUE})
dxrt_get(result VAR DXRT_TEST_VALUE DEFAULT "default" SOURCE_VAR source)
assert_equal("${result}" "default" "default")
assert_equal("${source}" "default" "default source")
