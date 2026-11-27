# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

# dxrt_get lives in utils.cmake. Include it by path: this file is loaded by the package Config
# before CMAKE_MODULE_PATH is extended.
include("${CMAKE_CURRENT_LIST_DIR}/utils.cmake")

set(_DXRT_LOG_LEVELS FATAL ERROR WARNING INFO DEBUG)

# Sets <out_var> to the DXRT_LOG_LEVEL threshold (0-4). Resolved once, on first use. An invalid
# value falls back to the default here: the platform component reports it as an error.
#   _dxrt_log_threshold(<out_var>)
function(_dxrt_log_threshold out_var)
    get_property(resolved GLOBAL PROPERTY _DXRT_LOG_THRESHOLD SET)
    if(NOT resolved)
        dxrt_get(DXRT_LOG_LEVEL DEFAULT 3)
        if(NOT DXRT_LOG_LEVEL MATCHES "^[0-4]$")
            set(DXRT_LOG_LEVEL 3)
        endif()
        set_property(GLOBAL PROPERTY _DXRT_LOG_THRESHOLD "${DXRT_LOG_LEVEL}")
    endif()
    get_property(threshold GLOBAL PROPERTY _DXRT_LOG_THRESHOLD)
    set(${out_var} "${threshold}" PARENT_SCOPE)
endfunction()

#[=======================================================================[.rst:
dxrt_log
--------

Print a framework message at configure time, prefixed with ``[DXRT]`` and filtered by
``DXRT_LOG_LEVEL``.

.. code-block:: cmake

   dxrt_log(<level> [CONTEXT <subsystem>] <message>...)

``<level>`` selects the severity, the native ``message()`` mode it maps to, and the lowest
``DXRT_LOG_LEVEL`` at which it is printed:

=========== =========================== =======================================
Level       ``message()`` mode          Printed
=========== =========================== =======================================
``FATAL``   ``FATAL_ERROR``             always; stops processing
``ERROR``   ``SEND_ERROR``              always; configuration continues, the
                                        generate step is skipped
``WARNING`` ``WARNING``                 ``DXRT_LOG_LEVEL`` 2 or higher
``INFO``    ``STATUS``                  ``DXRT_LOG_LEVEL`` 3 or higher
``DEBUG``   ``STATUS``                  ``DXRT_LOG_LEVEL`` 4
=========== =========================== =======================================

Failures are never filtered: hiding the reason of a failed configure is not useful, so level 0
silences only warnings and status output.

The message arguments are concatenated without a separator, so a multi-line diagnostic can be
written as one argument per line. ``CONTEXT`` names the subsystem (a lowercase identifier, for
example ``toolchain``) and is printed as ``[DXRT][<subsystem>]``. The literal ``[DXRT]`` prefix is
kept so that framework output stays greppable in an application's build log.

``DXRT_LOG_LEVEL`` is resolved with ``dxrt_get`` on the first call (default 3), so a
later change within the same configure run has no effect.

Examples:

.. code-block:: cmake

   dxrt_log(INFO "Platform: ${DXRT_PLATFORM}")
   dxrt_log(WARNING CONTEXT toolchain "No toolchain file for ${DXRT_TARGET}")
   dxrt_log(FATAL "Invalid DXRT_PLATFORM: ${DXRT_PLATFORM}\n"
                  "     Valid options: zephyr, bm, posix, noos")
#]=======================================================================]
function(dxrt_log level)
    # list(FIND) rather than IN_LIST: this file can run in scripts that set no policy version.
    list(FIND _DXRT_LOG_LEVELS "${level}" level_index)
    if(level_index EQUAL -1)
        list(JOIN _DXRT_LOG_LEVELS ", " known)
        message(FATAL_ERROR "dxrt_log: unknown level '${level}' (valid: ${known})")
    endif()

    set(prefix "[DXRT]")
    set(first 1)
    if("${ARGV1}" STREQUAL "CONTEXT")
        if(NOT ARGC GREATER 3 OR NOT "${ARGV2}" MATCHES "^[a-z][a-z0-9_]*$")
            message(FATAL_ERROR
                "dxrt_log: CONTEXT needs a lowercase identifier and a message after it")
        endif()
        string(APPEND prefix "[${ARGV2}]")
        set(first 3)
    elseif(NOT ARGC GREATER 1)
        message(FATAL_ERROR "dxrt_log: a message is required")
    endif()

    # Concatenate ARGV<i> rather than ${ARGN}, which would split a message containing ';'.
    set(text "${prefix} ")
    math(EXPR last "${ARGC} - 1")
    foreach(index RANGE ${first} ${last})
        string(APPEND text "${ARGV${index}}")
    endforeach()

    if(level STREQUAL "FATAL")
        message(FATAL_ERROR "${text}")
    elseif(level STREQUAL "ERROR")
        message(SEND_ERROR "${text}")
    endif()

    _dxrt_log_threshold(threshold)
    if(level STREQUAL "WARNING" AND threshold GREATER_EQUAL 2)
        message(WARNING "${text}")
    elseif(level STREQUAL "INFO" AND threshold GREATER_EQUAL 3)
        message(STATUS "${text}")
    elseif(level STREQUAL "DEBUG" AND threshold GREATER_EQUAL 4)
        message(STATUS "${text}")
    endif()
endfunction()

#[=======================================================================[.rst:
dxrt_package_message
--------------------

``dxrt_log`` for code that runs inside ``find_package(DataxRtFramework)``.

.. code-block:: cmake

   dxrt_package_message(<level> [CONTEXT <subsystem>] <message>...)

Takes the arguments of ``dxrt_log``. With ``find_package(... QUIET)`` it prints nothing below
``ERROR``, so ``QUIET`` silences status and warnings but not failures.
#]=======================================================================]
function(dxrt_package_message level)
    if(DataxRtFramework_FIND_QUIETLY AND NOT level MATCHES "^(FATAL|ERROR)$")
        return()
    endif()
    dxrt_log(${level} ${ARGN})
endfunction()
