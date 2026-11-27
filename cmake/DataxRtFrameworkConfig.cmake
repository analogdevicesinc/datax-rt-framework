# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ==============================================================================
# Config-mode package entrypoint for DataX RT Framework.
# ==============================================================================
#
# Find and load the DataX RT Framework for external projects.
#
# This package config validates the located DataX RT Framework checkout and makes it
# available for consumption by external projects.
#
# Usage:
#   set(DXRT_PLATFORM ...) / set(DXRT_TARGET ...)
#   find_package(DataxRtFramework [version] [REQUIRED] [QUIET] [COMPONENTS <component>...])
#   project(...)
#
# Called before project(), it resolves the build once, activates the runtime (Zephyr board and
# modules) and loads the framework at the end of project(). Calling it after project() is
# accepted only where the application already chose its toolchain (dxrt_late_entry.cmake).
#
# CMake locates this config using its standard package search rules. The framework root
# always belongs to this config; workspace environment variables cannot redirect it.
# DataxRtFramework_DIR names the config directory; DataxRtFramework_ROOT is a search prefix.
#
# Components (default: everything except testing; each pulls in what it needs):
#   atl         dxrt::atl; standalone, needs no platform, target or toolchain
#   platform    validates DXRT_PLATFORM and DXRT_LOG_LEVEL; standalone
#   target      DXRT_TARGET, toolchain and Zephyr setup; needs platform
#   core        dxrt::core, platform layer and SoC abstractions; needs atl and target
#   components  dxrt::components and every dxrt::<module> (e.g., dxrt::gain, dxrt::ad7124);
#               needs core
#   testing     dxrt::testing and the dxrt::test_* targets; needs core
# Components load incrementally: a later call may request more components.
# dxrt_components_loaded(<var> [<component>...]) reports whether components are loaded.
#
# After find_package returns:
#   - The requested components are available as dxrt::* targets
#   - DataxRtFramework_SOURCE_DIR is set to the resolved source directory
#   - DataxRtFramework_VERSION is set from the package version file
#
# ==============================================================================

include(FindPackageHandleStandardArgs)

# The framework requires CMake 3.31, as the root CMakeLists.txt declares. Its modules also return
# values with return(PROPAGATE), which a consumer whose cmake_minimum_required leaves CMP0140 OLD
# ignores silently, so the policy is pinned below.
if(CMAKE_VERSION VERSION_LESS 3.31)
    message(FATAL_ERROR
        "[DXRT] The DataX-RT framework needs CMake 3.31 or newer; found ${CMAKE_VERSION}."
    )
endif()
cmake_policy(SET CMP0140 NEW)

# The framework entry: dxrt_log() and dxrt_package_message() (silenced by find_package(... QUIET)),
# dxrt_components_loaded() and dxrt_load_framework().
include("${CMAKE_CURRENT_LIST_DIR}/dxrt_default.cmake")

# ------------------------------------------------------------------------------
# Components
# ------------------------------------------------------------------------------

_dxrt_resolve_components(_dxrt_components _dxrt_unknown_component
    ${DataxRtFramework_FIND_COMPONENTS})
if(_dxrt_unknown_component)
    list(JOIN _DXRT_KNOWN_COMPONENTS ", " _dxrt_known_display)
    string(CONCAT DataxRtFramework_NOT_FOUND_MESSAGE
        "[DXRT] Unknown component '${_dxrt_unknown_component}'. "
        "Valid components: ${_dxrt_known_display}."
    )
    set(DataxRtFramework_FOUND FALSE)
    return()
endif()
foreach(_dxrt_component IN LISTS _dxrt_components)
    set(DataxRtFramework_${_dxrt_component}_FOUND TRUE)
endforeach()

dxrt_components_loaded(_dxrt_all_loaded ${DataxRtFramework_FIND_COMPONENTS})
if(_dxrt_all_loaded)
    set(DataxRtFramework_FOUND TRUE)
    return()
endif()

# ------------------------------------------------------------------------------
# Root discovery
# ------------------------------------------------------------------------------
cmake_path(SET _dxrt_root NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/..")
dxrt_package_message(INFO "Root (cmake-discovered): ${_dxrt_root}")

# Structural validation
set(_required_files
    "${_dxrt_root}/CMakeLists.txt"
    "${_dxrt_root}/cmake/modules/utils.cmake"
)
set(_required_dirs
    "${_dxrt_root}/lib/core"
    "${_dxrt_root}/lib/modules"
)

set(_dxrt_structure_valid TRUE)
foreach(_f IN LISTS _required_files)
    if(NOT EXISTS "${_f}")
        set(_dxrt_structure_valid FALSE)
        break()
    endif()
endforeach()
if(_dxrt_structure_valid)
    foreach(_d IN LISTS _required_dirs)
        if(NOT EXISTS "${_d}")
            set(_dxrt_structure_valid FALSE)
            break()
        endif()
    endforeach()
endif()

if(NOT _dxrt_structure_valid)
    if(DataxRtFramework_FIND_REQUIRED)
        dxrt_log(FATAL "Framework not found at: ${_dxrt_root}")
    endif()
    set(DataxRtFramework_FOUND FALSE)
    return()
endif()

# ------------------------------------------------------------------------------
# Pre-project setup
# ------------------------------------------------------------------------------
# Resolved output, not a discovery input. PROJECT_NAME may name the consuming application.
set(DataxRtFramework_SOURCE_DIR "${_dxrt_root}")

# ------------------------------------------------------------------------------
# Framework loading
# ------------------------------------------------------------------------------

# Set flag to prevent examples building when used externally.
set(_DXRT_EXTERNAL_USAGE TRUE)

dxrt_package_message(INFO "Loading framework from: ${_dxrt_root}")
# PROJECT_NAME is set by project() in this run; CMAKE_PROJECT_NAME survives in the cache.
if(DEFINED PROJECT_NAME AND NOT "${PROJECT_NAME}" STREQUAL "")
    # After project() the toolchain is fixed. A request that needs the target is only accepted
    # where the application selected it already; the platform is validated first.
    dxrt_components_loaded(_dxrt_target_loaded target)
    if("target" IN_LIST _dxrt_components AND NOT _dxrt_target_loaded)
        dxrt_load_framework(platform)
        include("${CMAKE_CURRENT_LIST_DIR}/dxrt_late_entry.cmake")
    endif()
    unset(_dxrt_target_loaded)
    dxrt_load_framework(${DataxRtFramework_FIND_COMPONENTS})
else()
    # No project() yet: resolve the build now, and load the framework at the end of project().
    include("${CMAKE_CURRENT_LIST_DIR}/dxrt_pre_project.cmake")
endif()

# ------------------------------------------------------------------------------
# CMake integration
# ------------------------------------------------------------------------------
find_package_handle_standard_args(DataxRtFramework
    FOUND_VAR DataxRtFramework_FOUND
    REQUIRED_VARS _dxrt_root
    VERSION_VAR DataxRtFramework_VERSION
    HANDLE_VERSION_RANGE
)

if(DataxRtFramework_FOUND)
    dxrt_package_message(INFO "DataX RT Framework successfully loaded")
    dxrt_package_message(INFO "Source directory: ${DataxRtFramework_SOURCE_DIR}")
    dxrt_package_message(INFO "Version: ${DataxRtFramework_VERSION}")
    dxrt_package_message(INFO "Platform: ${DXRT_PLATFORM}")
    dxrt_package_message(INFO "Components available as dxrt::* targets")
endif()
