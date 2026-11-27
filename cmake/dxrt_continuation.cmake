# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Second half of find_package(DataxRtFramework) when it was called before project(). CMake
# includes this file at the end of project() through CMAKE_PROJECT_INCLUDE, in the scope of the
# project() caller, with the languages and toolchain established.
#
# It runs once: the lifecycle state is the guard, so a later project() call, or a try_compile()
# (a separate CMake process with no lifecycle state), skips it.

get_property(_dxrt_state GLOBAL PROPERTY DXRT_LIFECYCLE_STATE)
if(NOT _dxrt_state STREQUAL "PRE_PROJECT_RESOLVED")
    return()
endif()

# Restore and run what the application had registered before the framework took the hook.
get_property(_dxrt_previous GLOBAL PROPERTY DXRT_PREVIOUS_PROJECT_INCLUDE)
set(CMAKE_PROJECT_INCLUDE "${_dxrt_previous}")
foreach(_dxrt_file IN LISTS _dxrt_previous)
    include("${_dxrt_file}")
endforeach()
unset(_dxrt_previous)
unset(_dxrt_file)
unset(_dxrt_state)

include(modules/lifecycle)
dxrt_lifecycle_transition(PROJECT_INITIALISED)
dxrt_lifecycle_check_inputs()

# Everything that needs the languages: the components the pre-project half did not load.
get_property(_dxrt_requested GLOBAL PROPERTY DXRT_REQUESTED_COMPONENTS)
dxrt_load_framework(${_dxrt_requested})
unset(_dxrt_requested)
