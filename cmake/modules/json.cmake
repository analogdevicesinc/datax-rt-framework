# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/logging.cmake")

# The helpers below return values with return(PROPAGATE), which CMP0140 OLD ignores without any
# diagnostic, leaving every output variable empty. Fail on a CMake older than the framework
# minimum, and pin the policy for the functions defined here so consumers with a low
# cmake_minimum_required work.
if(CMAKE_VERSION VERSION_LESS 3.31)
    dxrt_log(FATAL
        "CMake 3.31 or newer is required for return(PROPAGATE); found ${CMAKE_VERSION}."
    )
endif()
cmake_policy(SET CMP0140 NEW)

# These private JSON primitives support the registry-specific helpers below.

function(_dxrt_json_type json output_var)
    string(JSON _value ERROR_VARIABLE _error TYPE "${json}" ${ARGN})
    if(NOT _error STREQUAL "NOTFOUND")
        dxrt_log(FATAL "Could not read JSON type '${ARGN}': ${_error}")
    endif()
    set(${output_var} "${_value}")
    return(PROPAGATE ${output_var})
endfunction()

function(_dxrt_json_get json output_var)
    string(JSON _value ERROR_VARIABLE _error GET "${json}" ${ARGN})
    if(NOT _error STREQUAL "NOTFOUND")
        dxrt_log(FATAL "Could not read JSON value '${ARGN}': ${_error}")
    endif()
    set(${output_var} "${_value}")
    return(PROPAGATE ${output_var})
endfunction()

function(_dxrt_json_length json output_var)
    string(JSON _length ERROR_VARIABLE _error LENGTH "${json}" ${ARGN})
    if(NOT _error STREQUAL "NOTFOUND")
        dxrt_log(FATAL "Could not read JSON length '${ARGN}': ${_error}")
    endif()
    set(${output_var} "${_length}")
    return(PROPAGATE ${output_var})
endfunction()

# Reads a JSON file and verifies its root is an object. Makes no assumption about the
# object's shape beyond that -- see _dxrt_registry_load() for the registry-specific schema.
function(_dxrt_json_read_file file_path output_var)
    if(NOT EXISTS "${file_path}")
        dxrt_log(FATAL "JSON file not found: ${file_path}")
    endif()

    file(READ "${file_path}" _json)
    # Not _dxrt_json_type(): the diagnostics here name the file and distinguish a parse
    # failure from a wrong root type.
    string(JSON _root_type ERROR_VARIABLE _error TYPE "${_json}")
    if(NOT _error STREQUAL "NOTFOUND")
        dxrt_log(FATAL "Invalid JSON object in '${file_path}': ${_error}")
    endif()
    if(NOT _root_type STREQUAL "OBJECT")
        dxrt_log(FATAL
            "Invalid JSON object in '${file_path}': the root is ${_root_type}, "
            "expected an OBJECT"
        )
    endif()

    set(${output_var} "${_json}")
    return(PROPAGATE ${output_var})
endfunction()

# Loads and validates the resolver's JSON output (dxrt_build_config.json): an object with
# artifact_version == "1" and a "packages" array.
function(_dxrt_registry_load file_path output_var)
    _dxrt_json_read_file("${file_path}" _json)

    string(JSON _artifact_version ERROR_VARIABLE _error GET "${_json}" artifact_version)
    if(NOT _error STREQUAL "NOTFOUND")
        dxrt_log(FATAL "Package registry '${file_path}' has no artifact_version: ${_error}")
    elseif(NOT _artifact_version STREQUAL "1")
        dxrt_log(FATAL
            "Package registry '${file_path}' has unsupported artifact_version "
            "'${_artifact_version}' (expected 1)"
        )
    endif()
    _dxrt_json_type("${_json}" _packages_type packages)
    if(NOT _packages_type STREQUAL "ARRAY")
        dxrt_log(FATAL "Package registry has no valid 'packages' array")
    endif()

    set(${output_var} "${_json}")
    return(PROPAGATE ${output_var})
endfunction()

# Sets every entry of the registry's "variables" object in the caller's scope. Values are
# strings; a ';'-separated string is a CMake list.
function(_dxrt_registry_set_variables registry_file)
    _dxrt_registry_load("${registry_file}" _json)
    _dxrt_json_type("${_json}" _variables_type variables)
    if(NOT _variables_type STREQUAL "OBJECT")
        dxrt_log(FATAL "Package registry has no valid 'variables' object")
    endif()

    _dxrt_json_length("${_json}" _count variables)
    if(_count EQUAL 0)
        return()
    endif()
    math(EXPR _last "${_count} - 1")
    foreach(_index RANGE 0 ${_last})
        string(JSON _name MEMBER "${_json}" variables ${_index})
        if(NOT _name MATCHES "^DXRT_[A-Za-z0-9_]+$" AND
           NOT _name MATCHES "^DXRT_COMPAT_RESTRICTED_[a-z][a-z0-9_]*::[A-Za-z0-9_]+$")
            dxrt_log(FATAL
                "Package registry variable '${_name}' is not a DXRT_ variable"
            )
        endif()
        _dxrt_json_get("${_json}" _value variables "${_name}")
        set(${_name} "${_value}" PARENT_SCOPE)
    endforeach()
endfunction()

# Sets every entry of the registry's optional "defaults" object in the caller's scope unless the
# variable is already defined there or in the cache, so a -D option, preset or earlier set() wins
# over the value derived from the target description. An artifact without "defaults" sets nothing.
function(_dxrt_registry_set_defaults registry_file)
    _dxrt_registry_load("${registry_file}" _json)
    string(JSON _defaults_type ERROR_VARIABLE _error TYPE "${_json}" defaults)
    if(NOT _error STREQUAL "NOTFOUND")
        return()
    endif()
    if(NOT _defaults_type STREQUAL "OBJECT")
        dxrt_log(FATAL "Package registry has no valid 'defaults' object")
    endif()

    _dxrt_json_length("${_json}" _count defaults)
    if(_count EQUAL 0)
        return()
    endif()
    math(EXPR _last "${_count} - 1")
    foreach(_index RANGE 0 ${_last})
        string(JSON _name MEMBER "${_json}" defaults ${_index})
        if(NOT _name MATCHES "^DXRT_[A-Za-z0-9_]+$")
            dxrt_log(FATAL
                "Package registry default '${_name}' is not a DXRT_ variable"
            )
        endif()
        _dxrt_json_get("${_json}" _value defaults "${_name}")
        dxrt_get(_resolved VAR ${_name} NO_ENV DEFAULT "${_value}")
        set(${_name} "${_resolved}" PARENT_SCOPE)
    endforeach()
endfunction()

function(_dxrt_registry_get_package_paths registry_file integration output_var)
    if(NOT integration STREQUAL "modules" AND NOT integration STREQUAL "targets")
        dxrt_log(FATAL "Unknown package integration kind: ${integration}")
    endif()

    _dxrt_registry_load("${registry_file}" _json)
    _dxrt_json_length("${_json}" _package_count packages)
    set(_paths)
    if(_package_count GREATER 0)
        math(EXPR _last_package "${_package_count} - 1")
        foreach(_package_index RANGE 0 ${_last_package})
            string(JSON _integrations_type ERROR_VARIABLE _error TYPE
                "${_json}" packages ${_package_index} integrations)
            if(NOT _error STREQUAL "NOTFOUND")
                continue()
            endif()
            if(NOT _integrations_type STREQUAL "OBJECT")
                dxrt_log(FATAL
                    "Package registry entry ${_package_index} has invalid integrations data"
                )
            endif()

            string(JSON _paths_type ERROR_VARIABLE _error TYPE
                "${_json}" packages ${_package_index} integrations ${integration})
            if(NOT _error STREQUAL "NOTFOUND")
                continue()
            endif()
            if(NOT _paths_type STREQUAL "ARRAY")
                dxrt_log(FATAL
                    "Package registry entry ${_package_index} has invalid "
                    "integrations.${integration}; expected an array"
                )
            endif()

            _dxrt_json_length(
                "${_json}" _path_count packages ${_package_index} integrations ${integration})
            if(_path_count EQUAL 0)
                continue()
            endif()
            math(EXPR _last_path "${_path_count} - 1")
            foreach(_path_index RANGE 0 ${_last_path})
                _dxrt_json_get(
                    "${_json}" _path packages ${_package_index} integrations ${integration}
                    ${_path_index})
                if(NOT IS_ABSOLUTE "${_path}")
                    dxrt_log(FATAL
                        "Package integration path must be absolute: '${_path}'"
                    )
                endif()
                if(NOT IS_DIRECTORY "${_path}" OR NOT EXISTS "${_path}/CMakeLists.txt")
                    dxrt_log(WARNING
                        "Package ${integration} path '${_path}' is not addable — skipped"
                    )
                    continue()
                endif()
                string(REPLACE ";" "\\;" _path "${_path}")
                list(APPEND _paths "${_path}")
            endforeach()
        endforeach()
    endif()

    set(${output_var} "${_paths}")
    return(PROPAGATE ${output_var})
endfunction()
