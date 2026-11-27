# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# PATH_LIST splits environment values on the host path separator. Duplicates keep their
# highest-ranked position, also with REVERSE, which only flips the order the sources are visited.
include("${DXRT_CMAKE_TEST_PRELUDE}")

if(CMAKE_HOST_WIN32)
    set(separator ";")
else()
    set(separator ":")
endif()
set(ENV{DXRT_TEST_PATHS} "/dup${separator}/env_only")
set(DXRT_TEST_PATHS "/dup;/normal_only")

dxrt_get(result VAR DXRT_TEST_PATHS MERGE PATH_LIST)
assert_list_equal(result "/dup;/normal_only;/env_only" "merged paths")

dxrt_get(result VAR DXRT_TEST_PATHS MERGE REVERSE PATH_LIST)
assert_list_equal(result "/env_only;/dup;/normal_only" "reversed merged paths")

# Unlike the single-value form, MERGE never writes the environment value to the cache.
if(DEFINED CACHE{DXRT_TEST_PATHS})
    message(FATAL_ERROR "merged environment paths must not be written to the cache")
endif()
