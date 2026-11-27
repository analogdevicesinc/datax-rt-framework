# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ENV replaces the environment names to read, and NO_ENV skips the environment entirely.
include("${DXRT_CMAKE_TEST_PRELUDE}")

set(ENV{DXRT_TEST_VALUE} "same-name")
set(ENV{DXRT_TEST_FIRST} "")
set(ENV{DXRT_TEST_SECOND} "second")

# The same-name variable is not read, and the empty first name is skipped.
dxrt_get(result VAR DXRT_TEST_VALUE ENV DXRT_TEST_FIRST DXRT_TEST_SECOND SOURCE_VAR source)
assert_equal("${result}" "second" "named environment variables")
assert_equal("${source}" "environment" "named environment source")

dxrt_get(result VAR DXRT_TEST_VALUE NO_ENV DEFAULT "fallback" SOURCE_VAR source)
assert_equal("${result}" "fallback" "NO_ENV")
assert_equal("${source}" "default" "NO_ENV source")
