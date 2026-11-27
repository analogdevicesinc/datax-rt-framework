# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

function(register_module_test scenario)
    add_test(
        NAME register_module.${scenario}
        COMMAND bash
        ${CMAKE_CURRENT_SOURCE_DIR}/../common/run_test.sh
        ${scenario}
        ${CMAKE_CURRENT_SOURCE_DIR}/${scenario}
        ${DXRT_CMAKE_TEST_BUILD_ROOT}/register_module/${scenario}
        ${DXRT_CMAKE_TEST_PROJECT_ROOT}
    )
endfunction()

register_module_test(module_dependencies_skip)
register_module_test(package_dependencies_lazy)
