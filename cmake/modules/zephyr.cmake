# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Zephyr integration. find_package(DataxRtFramework) before project() loads Zephyr for the target
# (cmake/dxrt_activation.cmake); the framework and its packages contribute devicetree bindings as
# Zephyr modules (zephyr/module.yml) listed in ZEPHYR_EXTRA_MODULES or a west manifest. This module
# checks that the board and the module setup match the target.

include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/logging.cmake")

# Warns when the Zephyr board the application loaded is not the one the target builds for.
# The application's board is kept; the pre-project activation selects the target's board only
# when the application has not.
function(dxrt_zephyr_check_board)
    if(NOT Zephyr_FOUND)
        dxrt_log(FATAL
            "DXRT_PLATFORM is 'zephyr' but Zephyr is not loaded. Call "
            "find_package(DataxRtFramework) before project(); it loads Zephyr for the target."
        )
    endif()

    string(REGEX REPLACE "^/" "" _qualifiers "${BOARD_QUALIFIERS}")
    set(_board_target "${BOARD}")
    if(_qualifiers)
        string(APPEND _board_target "/${_qualifiers}")
    endif()
    if(NOT _board_target STREQUAL DXRT_ZEPHYR_BOARD_TARGET)
        dxrt_log(WARNING
            "Zephyr was configured for the board '${_board_target}', but target "
            "'${DXRT_TARGET}' builds for '${DXRT_ZEPHYR_BOARD_TARGET}'. The "
            "application's board is kept."
        )
    endif()
endfunction()

# Returns the ZEPHYR_<NAME>_MODULE_DIR variable name for the module rooted at <root>, or ""
# when <root> is not a Zephyr module.
function(_dxrt_zephyr_module_var root out_var)
    set(${out_var} "" PARENT_SCOPE)
    if(NOT EXISTS "${root}/zephyr/module.yml")
        return()
    endif()
    file(STRINGS "${root}/zephyr/module.yml" _name_line REGEX "^name:" LIMIT_COUNT 1)
    string(REGEX REPLACE "^name:[ \t]*" "" _name "${_name_line}")
    string(MAKE_C_IDENTIFIER "${_name}" _name)
    string(TOUPPER "${_name}" _name)
    set(${out_var} "ZEPHYR_${_name}_MODULE_DIR" PARENT_SCOPE)
endfunction()

# Checks that the framework's Zephyr module is loaded. A selected package's module is only
# needed when the app uses its devicetree bindings, which only the app knows, so it warns.
function(dxrt_zephyr_check_modules)
    foreach(_root IN LISTS DataxRtFramework_SOURCE_DIR DXRT_PACKAGE_PATHS)
        _dxrt_zephyr_module_var("${_root}" _module_var)
        if(NOT _module_var OR DEFINED ${_module_var})
            continue()
        endif()
        if(_root STREQUAL DataxRtFramework_SOURCE_DIR)
            set(_severity FATAL)
        else()
            set(_severity WARNING)
        endif()
        dxrt_log(${_severity}
            "The Zephyr module at '${_root}' is not part of this Zephyr build, so its "
            "devicetree bindings are unavailable. Add it before find_package(Zephyr), e.g. "
            "list(APPEND ZEPHYR_EXTRA_MODULES \"${_root}\") or a west manifest entry."
        )
    endforeach()
endfunction()

# Directory that holds zephyr/zephyr.{elf,hex} for flashing.
set(DXRT_ZEPHYR_APPLICATION_BINARY_DIR "${APPLICATION_BINARY_DIR}")
