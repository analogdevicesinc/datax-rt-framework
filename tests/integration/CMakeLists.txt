# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Validators are provided by dxrt::test_validators; see cmake/modules/testing.cmake.
set(LIST_SOURCES validator_node_test.cpp)

set(TEST_INTEGRATION_DEPENDENCIES
    dxrt::counter
    dxrt::gain
    dxrt::sinewave
)

register_module(
    NAME test_integration
        SOURCES ${LIST_SOURCES}
)

return(PROPAGATE TEST_INTEGRATION_DEPENDENCIES)