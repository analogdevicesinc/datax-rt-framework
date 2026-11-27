# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

function(assert_equal actual expected context)
    if(NOT "${actual}" STREQUAL "${expected}")
        message(SEND_ERROR
            "${context}: expected '${expected}', got '${actual}'"
        )
        cmake_language(EXIT 1)
    endif()
endfunction()

function(assert_list_equal variable_name expected context)
    set(_actual "${${variable_name}}")
    if(NOT "${_actual}" STREQUAL "${expected}")
        message(SEND_ERROR
            "${context}: expected '${expected}', got '${_actual}'"
        )
        cmake_language(EXIT 1)
    endif()
endfunction()

function(assert_contains haystack needle context)
    string(FIND "${haystack}" "${needle}" _match_index)
    if(_match_index EQUAL -1)
        message(SEND_ERROR
            "${context}: expected to find '${needle}' in '${haystack}'"
        )
        cmake_language(EXIT 1)
    endif()
endfunction()