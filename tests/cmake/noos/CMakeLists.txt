# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

function(noos_test scenario)
    add_test(
        NAME noos.${scenario}
        COMMAND ${CMAKE_COMMAND}
        -S ${CMAKE_CURRENT_SOURCE_DIR}/${scenario}
        -B ${DXRT_CMAKE_TEST_BUILD_ROOT}/noos/${scenario}
        -DPROJECT_ROOT=${DXRT_CMAKE_TEST_PROJECT_ROOT}
    )
endfunction()

noos_test(downloads_sources)
