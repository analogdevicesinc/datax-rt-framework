#
# Copyright (c) 2024-2026 Analog Devices, Inc.
#
# SPDX-License-Identifier: BSD-3-Clause
#

# Register DataxRtFramework in the CMake user package registry
#
# This writes a reference file which installs DataxRtFrameworkConfig into:
#   Linux/macOS : ~/.cmake/packages/DataxRtFramework
#   Windows     : HKEY_CURRENT_USER
#
# DataxRtFrameworkConfig package allows for find_package(DataxRtFramework)
# to work when the framework is not on CMAKE_PREFIX_PATH.
#
# Usage:
#   cmake -P dxrt_export.cmake
#

string(MD5 _MD5_SUM "${CMAKE_CURRENT_LIST_DIR}")

if(WIN32)
    set(_DXRT_EXPORT_LOCATION "HKEY_CURRENT_USER\\Software\\Kitware\\CMake\\Packages\\DataxRtFramework")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E write_regv
        "${_DXRT_EXPORT_LOCATION}\\${_MD5_SUM}"
        "${CMAKE_CURRENT_LIST_DIR}"
    )
else()
    set(_DXRT_EXPORT_LOCATION "$ENV{HOME}/.cmake/packages/DataxRtFramework")
    file(MAKE_DIRECTORY "${_DXRT_EXPORT_LOCATION}")
    file(WRITE "${_DXRT_EXPORT_LOCATION}/${_MD5_SUM}" "${CMAKE_CURRENT_LIST_DIR}")
endif()

message("DataxRtFramework (${CMAKE_CURRENT_LIST_DIR})")
message("has been added to the user package registry in:")
message("  ${_DXRT_EXPORT_LOCATION}\n")

unset(_MD5_SUM)
unset(_DXRT_EXPORT_LOCATION)