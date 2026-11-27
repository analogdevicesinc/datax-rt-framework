# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Edge cases of single-value resolution: what counts as "no value".
include("${DXRT_CMAKE_TEST_PRELUDE}")

set(EMPTY_CACHED "" CACHE INTERNAL "")
set(EMPTY_CACHED "normal")
dxrt_get(result VAR EMPTY_CACHED SOURCE_VAR source)
assert_equal("${result}" "normal" "an empty cache entry is skipped")
assert_equal("${source}" "normal" "source of the skipped-cache lookup")

# PARSE_ARGV keeps a list-valued DEFAULT as one argument.
dxrt_get(result VAR MISSING DEFAULT "one;two")
assert_equal("${result}" "one;two" "list-valued default")

# An unresolved lookup, including an empty DEFAULT, leaves the output untouched.
set(output "unchanged")
dxrt_get(output VAR MISSING SOURCE_VAR source)
assert_equal("${output}" "unchanged" "no source")
assert_equal("${source}" "unspecified" "no source is reported")

dxrt_get(output VAR MISSING DEFAULT "" SOURCE_VAR source)
assert_equal("${output}" "unchanged" "empty default")
assert_equal("${source}" "unspecified" "empty default is reported as unspecified")
