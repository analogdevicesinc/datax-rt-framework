# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Version file for find_package() against the source tree. The version comes from the
# framework's project() call, its single source; compatibility is delegated to
# write_basic_package_version_file() so the standard CMake semantics (including version
# ranges) apply. Packages use the same approach in their own ConfigVersion.cmake.

file(READ "${CMAKE_CURRENT_LIST_DIR}/../CMakeLists.txt" _dxrt_content)
string(CONCAT _dxrt_version_regex
    "project\\([ \t\r\n]*DataxRtFramework[ \t\r\n][^)]*"
    "VERSION[ \t\r\n]+([0-9]+\\.[0-9]+\\.[0-9]+)"
)
if(NOT _dxrt_content MATCHES "${_dxrt_version_regex}")
    unset(_dxrt_content)
    unset(_dxrt_version_regex)
    set(PACKAGE_VERSION "unknown")
    set(PACKAGE_VERSION_UNSUITABLE TRUE)
    return()
endif()
unset(_dxrt_content)
unset(_dxrt_version_regex)

include(CMakePackageConfigHelpers)
set(_dxrt_version_out "${CMAKE_BINARY_DIR}/CMakeFiles/DataxRtFramework/ConfigVersion.cmake")
write_basic_package_version_file("${_dxrt_version_out}"
    VERSION "${CMAKE_MATCH_1}"
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT
)
include("${_dxrt_version_out}")
unset(_dxrt_version_out)
