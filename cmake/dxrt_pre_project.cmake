# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# dxrt_pre_project.cmake — first half of find_package(DataxRtFramework)
# ==============================================================================
#
# Included by DataxRtFrameworkConfig.cmake and the root CMakeLists.txt when no project() has run
# yet. It loads the components the build depends on before any toolchain is selected:
#
#   1. platform and target: DXRT_PLATFORM, DXRT_TARGET, DXRT_LOG_LEVEL and the build-configuration
#      registry (packages, toolchain, board), resolved once for the rest of the configure run
#   2. runtime activation from that registry (dxrt_activation.cmake)
#
# and then hands over to cmake/dxrt_continuation.cmake, which CMake runs at the end of project()
# to load the remaining components. A request that needs neither (atl alone) loads entirely there.
# Runs in the application's scope because later steps set variables project() must see.
#
# Requires dxrt_default.cmake to be included. The components come from
# DataxRtFramework_FIND_COMPONENTS (empty: the default set).

include("${CMAKE_CURRENT_LIST_DIR}/modules/lifecycle.cmake")

_dxrt_resolve_components(_dxrt_components _dxrt_unknown ${DataxRtFramework_FIND_COMPONENTS})
if(_dxrt_unknown)
    dxrt_log(FATAL "dxrt_pre_project: unknown component '${_dxrt_unknown}'")
endif()

dxrt_lifecycle_state(_dxrt_pre_state)
if(NOT _dxrt_pre_state STREQUAL "")
    # find_package(DataxRtFramework) was already called before project(): the inputs are
    # resolved once. A later request only adds components for the continuation to load.
    get_property(_dxrt_requested GLOBAL PROPERTY DXRT_REQUESTED_COMPONENTS)
    list(APPEND _dxrt_requested ${_dxrt_components})
    list(REMOVE_DUPLICATES _dxrt_requested)
    set_property(GLOBAL PROPERTY DXRT_REQUESTED_COMPONENTS "${_dxrt_requested}")
    unset(_dxrt_requested)
    unset(_dxrt_pre_state)
    unset(_dxrt_components)
    return()
endif()
unset(_dxrt_pre_state)
dxrt_lifecycle_transition(COLLECTING)
set_property(GLOBAL PROPERTY DXRT_REQUESTED_COMPONENTS "${_dxrt_components}")

if("target" IN_LIST _dxrt_components)
    dxrt_load_framework(platform target)
    dxrt_lifecycle_freeze_inputs()
    # Select the runtime: Zephyr board and modules, or the toolchain file for the target.
    include("${CMAKE_CURRENT_LIST_DIR}/dxrt_activation.cmake")
elseif("platform" IN_LIST _dxrt_components)
    dxrt_load_framework(platform)
endif()

dxrt_lifecycle_transition(PRE_PROJECT_RESOLVED)
dxrt_lifecycle_register_continuation()

unset(_dxrt_components)
