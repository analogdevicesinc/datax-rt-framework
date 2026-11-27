# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

foreach(route IN ITEMS routes not_directory package_root relative)
    add_test(
        NAME extra_targets.${route}
        COMMAND "${CMAKE_COMMAND}"
            "-DFRAMEWORK_ROOT=${DXRT_CMAKE_TEST_PROJECT_ROOT}"
            "-DCASE_DIR=${DXRT_CMAKE_TEST_BUILD_ROOT}/extra_targets/${route}"
            "-DROUTE=${route}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/extra_targets.cmake"
    )
endforeach()
