# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

# Loads a single module root
function(_dxrt_load_module ROOT)
    if(NOT IS_DIRECTORY "${ROOT}")
        message(WARNING "[DXRT] Module root '${ROOT}' is not a directory — skipped")
        return()
    endif()
    if(NOT EXISTS "${ROOT}/CMakeLists.txt")
        message(WARNING "[DXRT] Module root '${ROOT}' has no CMakeLists.txt — skipped")
        return()
    endif()

    cmake_path(GET ROOT FILENAME _label)
    message(STATUS "[DXRT] Loading module: ${_label}  (${ROOT})")
    string(MAKE_C_IDENTIFIER "${_label}" _mod_id)
    string(MD5 _mod_hash "${ROOT}")
    string(SUBSTRING "${_mod_hash}" 0 8 _mod_suffix)
    add_subdirectory("${ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/lib/modules/${_mod_id}_${_mod_suffix}")
endfunction()

function(dxrt_load_modules)
    dxrt_get(DXRT_EXTRA_MODULES MERGE PATH_LIST)

    set(_roots "")
    foreach(_root IN LISTS DXRT_EXTRA_MODULES)
        list(APPEND _roots "${_root}")
    endforeach()
    list(APPEND _roots ${DXRT_PACKAGE_MODULE_PATH})
    list(APPEND _roots "${DataxRtFramework_SOURCE_DIR}/lib/modules")
    list(REMOVE_DUPLICATES _roots)

    foreach(_root IN LISTS _roots)
        message(STATUS "[DXRT] Searching module path: ${_root}")
        _dxrt_load_module("${_root}")
    endforeach()
endfunction()

function(dxrt_list_modules)
    get_property(_registered GLOBAL PROPERTY DXRT_REGISTERED_COMPONENTS)
    get_property(_skipped    GLOBAL PROPERTY DXRT_COMPAT_SKIPPED)

    message(STATUS "[DXRT] Registered modules: ${_registered}")

    if(_skipped)
        message(STATUS "[DXRT] Modules skipped due to target compat rules:")
        foreach(_entry IN LISTS _skipped)
            string(REGEX REPLACE "^([^:]+(::[^:]+)*):" "\\1 — " _entry_fmt "${_entry}")
            message(STATUS "  [skipped] ${_entry_fmt}")
        endforeach()
    else()
        message(STATUS "[DXRT] No modules skipped (no compat rules active or all passed)")
    endif()
endfunction()


dxrt_load_modules()
dxrt_list_modules()
