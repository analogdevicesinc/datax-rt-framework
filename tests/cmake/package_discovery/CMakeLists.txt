# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

foreach(route IN ITEMS prefix directory root environment_root)
    add_test(
        NAME package_discovery.${route}
        COMMAND "${CMAKE_COMMAND}"
            "-DFRAMEWORK_ROOT=${DXRT_CMAKE_TEST_PROJECT_ROOT}"
            "-DCASE_DIR=${DXRT_CMAKE_TEST_BUILD_ROOT}/package_discovery/${route}"
            "-DROUTE=${route}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/discovery.cmake"
    )
endforeach()

foreach(order IN ITEMS before after)
    add_test(
        NAME package_discovery.reconfigure_${order}_project
        COMMAND "${CMAKE_COMMAND}"
            "-DFRAMEWORK_ROOT=${DXRT_CMAKE_TEST_PROJECT_ROOT}"
            "-DCASE_DIR=${DXRT_CMAKE_TEST_BUILD_ROOT}/package_discovery/reconfigure_${order}"
            "-DORDER=${order}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/reconfigure.cmake"
    )
endforeach()
