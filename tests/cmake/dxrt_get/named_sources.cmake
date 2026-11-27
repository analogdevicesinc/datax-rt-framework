# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# VAR lists the names to look up, and the result may be stored under another name.
include("${DXRT_CMAKE_TEST_PRELUDE}")

# Without VAR, the output name is also the lookup name.
set(DXRT_TEST_TARGET "host")
dxrt_get(DXRT_TEST_TARGET)
assert_equal("${DXRT_TEST_TARGET}" "host" "lookup by output name")
assert_equal("${DXRT_TEST_TARGET_SOURCE}" "normal" "default source variable")

set(DXRT_TEST_SRC "value")
dxrt_get(result VAR DXRT_TEST_SRC)
assert_equal("${result}" "value" "result stored under another name")
assert_equal("${DXRT_TEST_SRC}" "value" "looked-up variable left unchanged")

set(DXRT_TEST_FIRST "first")
set(DXRT_TEST_SECOND "second")
dxrt_get(result VAR DXRT_TEST_FIRST DXRT_TEST_SECOND)
assert_equal("${result}" "first" "names are tried in order within a source")

# The source ranks before the name order: a later normal variable beats an earlier cache entry.
unset(DXRT_TEST_FIRST)
set(DXRT_TEST_FIRST "cached" CACHE INTERNAL "")
dxrt_get(result VAR DXRT_TEST_FIRST DXRT_TEST_SECOND)
assert_equal("${result}" "second" "source ranks before name order")
