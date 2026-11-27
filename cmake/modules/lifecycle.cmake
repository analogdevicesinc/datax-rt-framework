# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Load lifecycle of the framework around project(). The state lives in a global property so every
# directory scope and every find_package() call sees the same one.
#
#   (unset)               nothing has run
#   COLLECTING            the pre-project half is gathering the inputs the build depends on
#   PRE_PROJECT_RESOLVED  inputs resolved once and frozen; waiting for project()
#   PROJECT_INITIALISED   project() returned; the framework is being loaded
#
# That the targets and modules are registered is not a state of its own: the component load state
# (dxrt_components_loaded()) already records it.
#
# A build that calls find_package(DataxRtFramework) only after project() enters at
# PROJECT_INITIALISED and resolves its inputs there.

include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/components.cmake")

set(_DXRT_LIFECYCLE_TRANSITIONS
    "|COLLECTING"
    "|PROJECT_INITIALISED"
    "COLLECTING|PRE_PROJECT_RESOLVED"
    "PRE_PROJECT_RESOLVED|PROJECT_INITIALISED"
)
set(_DXRT_LIFECYCLE_FROZEN_STATES PRE_PROJECT_RESOLVED PROJECT_INITIALISED)

function(dxrt_lifecycle_state out_var)
    get_property(_state GLOBAL PROPERTY DXRT_LIFECYCLE_STATE)
    set(${out_var} "${_state}")
    return(PROPAGATE ${out_var})
endfunction()

# Moves to <state>, rejecting any step the diagram above does not allow.
function(dxrt_lifecycle_transition state)
    dxrt_lifecycle_state(_current)
    if(NOT "${_current}|${state}" IN_LIST _DXRT_LIFECYCLE_TRANSITIONS)
        dxrt_log(FATAL
            "Illegal load lifecycle transition '${_current}' -> '${state}'. "
            "DataxRtFramework was loaded in an unsupported order."
        )
    endif()
    set_property(GLOBAL PROPERTY DXRT_LIFECYCLE_STATE "${state}")
endfunction()

# True once the resolved inputs are frozen: from the end of the pre-project half on, and once the
# platform component has consumed them.
function(dxrt_lifecycle_is_frozen out_var)
    dxrt_lifecycle_state(_state)
    dxrt_components_loaded(_platform_loaded platform)
    if(_state IN_LIST _DXRT_LIFECYCLE_FROZEN_STATES OR _platform_loaded)
        set(${out_var} TRUE)
    else()
        set(${out_var} FALSE)
    endif()
    return(PROPAGATE ${out_var})
endfunction()

# Fails when an input is changed after it was frozen; <what> names the input.
function(dxrt_lifecycle_assert_unfrozen what)
    dxrt_lifecycle_is_frozen(_frozen)
    if(_frozen)
        dxrt_lifecycle_state(_state)
        dxrt_log(FATAL
            "${what} was changed after the build inputs were resolved (state ${_state}). "
            "Set it before the first find_package(DataxRtFramework)."
        )
    endif()
endfunction()

# Records the inputs the pre-project half resolved the build from. The target component is loaded
# from them once; dxrt_lifecycle_check_inputs() rejects any later change instead of ignoring it.
function(dxrt_lifecycle_freeze_inputs)
    set_property(GLOBAL PROPERTY DXRT_FROZEN_TARGET "${DXRT_TARGET}")
    set_property(GLOBAL PROPERTY DXRT_FROZEN_PLATFORM "${DXRT_PLATFORM}")
    set_property(GLOBAL PROPERTY DXRT_FROZEN_REQUIRED_PACKAGE_IDS "${DXRT_REQUIRED_PACKAGE_IDS}")
endfunction()

# Fails when the target, platform or package selection differs from what was frozen.
function(dxrt_lifecycle_check_inputs)
    foreach(_input IN ITEMS TARGET PLATFORM REQUIRED_PACKAGE_IDS)
        get_property(_frozen GLOBAL PROPERTY DXRT_FROZEN_${_input})
        if(NOT "${DXRT_${_input}}" STREQUAL "${_frozen}")
            dxrt_log(FATAL
                "DXRT_${_input} is '${DXRT_${_input}}', but the build inputs were "
                "resolved with '${_frozen}' at the first find_package(DataxRtFramework). Set "
                "it before that call; the resolved inputs are not recomputed."
            )
        endif()
    endforeach()
endfunction()

# Safety net for the deferred check below: project() never ran, so the continuation never did.
function(_dxrt_lifecycle_check_continued)
    dxrt_lifecycle_state(_state)
    if(_state STREQUAL "PRE_PROJECT_RESOLVED")
        dxrt_log(FATAL
            "find_package(DataxRtFramework) was called before project(), but project() "
            "did not run afterwards, so the framework was never loaded. Call project() after "
            "find_package(DataxRtFramework), and do not replace CMAKE_PROJECT_INCLUDE in between."
        )
    endif()
endfunction()

# Arranges for cmake/dxrt_continuation.cmake to run at the end of the next project(), after any
# CMAKE_PROJECT_INCLUDE the application already had. A macro, because the variable it sets must
# be visible to project() in the caller's scope.
macro(dxrt_lifecycle_register_continuation)
    set_property(GLOBAL PROPERTY DXRT_PREVIOUS_PROJECT_INCLUDE "${CMAKE_PROJECT_INCLUDE}")
    set(CMAKE_PROJECT_INCLUDE "${DataxRtFramework_SOURCE_DIR}/cmake/dxrt_continuation.cmake")
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _dxrt_lifecycle_check_continued)
endmacro()
