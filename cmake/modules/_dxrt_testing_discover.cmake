# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# POST_BUILD step of dxrt_discover_tests(): writes one add_test() per case reported by
# TEST_EXECUTABLE --list-tests into CTEST_FILE.

foreach(required IN ITEMS TEST_EXECUTABLE CTEST_FILE)
    if(NOT DEFINED ${required})
        message(FATAL_ERROR "_dxrt_testing_discover.cmake: ${required} is required")
    endif()
endforeach()

execute_process(
    COMMAND "${TEST_EXECUTABLE}" --list-tests
    TIMEOUT 60
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result STREQUAL "0")
    message(FATAL_ERROR
        "'${TEST_EXECUTABLE} --list-tests' failed (exit ${result}):\n${output}\n${error}"
    )
endif()

set(content "")
string(REPLACE "\n" ";" cases "${output}")
foreach(case IN LISTS cases)
    string(STRIP "${case}" case)
    if(case STREQUAL "")
        continue()
    endif()
    # CTest include files only accept the positional add_test() signature.
    string(APPEND content
        "add_test([=[${case}]=] [=[${TEST_EXECUTABLE}]=] [=[--filter=${case}]=])\n"
    )
    if(TEST_TIMEOUT)
        string(APPEND content
            "set_tests_properties([=[${case}]=] PROPERTIES TIMEOUT [=[${TEST_TIMEOUT}]=])\n"
        )
    endif()
endforeach()
file(WRITE "${CTEST_FILE}" "${content}")
