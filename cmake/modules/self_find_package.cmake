# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# In-tree packages/examples/tests call find_package(DataxRtFramework) to get this framework's
# targets, so they also work when built standalone against an installed copy. Here, in the
# framework's own tree, that call must resolve back to us instead of searching for another
# installed copy. Writing these redirect stubs is CMake's documented mechanism for that
# (see CMAKE_FIND_PACKAGE_REDIRECTS_DIR docs).
#
# Wired up via CMAKE_PROJECT_DataxRtFramework_INCLUDE (set before project() in the top-level
# CMakeLists.txt), so CMake includes this file right after project(DataxRtFramework) succeeds
# -- guaranteeing the redirect exists before any add_subdirectory() can call find_package().
file(WRITE "${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/dataxrtframework-config.cmake"
    "# Framework loaded in-tree by ${CMAKE_PARENT_LIST_FILE}\n")
file(WRITE "${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/dataxrtframework-config-version.cmake"
    "include(\"${DataxRtFramework_SOURCE_DIR}/cmake/DataxRtFrameworkConfigVersion.cmake\")\n")
