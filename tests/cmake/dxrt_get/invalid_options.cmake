# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Invalid calls and an unmet REQUIRED must stop configuration with a diagnostic naming the problem.
# message(FATAL_ERROR) aborts the script, so each case runs in its own cmake process.
set(cases reverse path_list merge_default required)

if(DXRT_GET_TEST_CASE)
    include("${DXRT_CMAKE_TEST_PRELUDE}")
    set(DXRT_TEST_VALUE "value")
    if(DXRT_GET_TEST_CASE STREQUAL "reverse")
        dxrt_get(result VAR DXRT_TEST_VALUE REVERSE)
    elseif(DXRT_GET_TEST_CASE STREQUAL "path_list")
        dxrt_get(result VAR DXRT_TEST_VALUE PATH_LIST)
    elseif(DXRT_GET_TEST_CASE STREQUAL "merge_default")
        dxrt_get(result VAR DXRT_TEST_VALUE MERGE DEFAULT "value")
    else()
        dxrt_get(result VAR DXRT_TEST_MISSING REQUIRED)
    endif()
    return()
endif()

set(expected_reverse "REVERSE.*requires MERGE")
set(expected_path_list "PATH_LIST.*requires MERGE")
set(expected_merge_default "cannot be combined with MERGE")
string(CONCAT expected_required
    "DXRT_TEST_MISSING is not set"
    ".*-DDXRT_TEST_MISSING=<value>"
    ".*environment variable DXRT_TEST_MISSING"
)

foreach(case IN LISTS cases)
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
            "-DDXRT_CMAKE_TEST_PRELUDE=${DXRT_CMAKE_TEST_PRELUDE}"
            "-DDXRT_GET_TEST_CASE=${case}"
            -P "${CMAKE_CURRENT_LIST_FILE}"
        RESULT_VARIABLE result
        ERROR_VARIABLE error
    )
    if(result EQUAL 0)
        message(FATAL_ERROR "'${case}' should have failed")
    endif()
    if(NOT error MATCHES "${expected_${case}}")
        message(FATAL_ERROR "'${case}': expected '${expected_${case}}' in:\n${error}")
    endif()
endforeach()
