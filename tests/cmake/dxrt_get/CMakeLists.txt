# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

function(dxrt_get_test scenario)
    add_test(
        NAME dxrt_get.${scenario}
        COMMAND "${CMAKE_COMMAND}"
        "-DDXRT_CMAKE_TEST_PRELUDE=${DXRT_CMAKE_TEST_PRELUDE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/${scenario}.cmake"
    )
endfunction()

dxrt_get_test(single_value_precedence)
dxrt_get_test(single_value_edge_cases)
dxrt_get_test(named_sources)
dxrt_get_test(environment_options)

dxrt_get_test(merge_values)
dxrt_get_test(merge_path_list)
dxrt_get_test(merge_empty)

dxrt_get_test(invalid_options)
