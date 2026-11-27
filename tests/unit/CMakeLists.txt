# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# ATL (container/utility) tests
set(DXRT_ATL_TEST_SOURCES
    src/vector_test.cpp
    src/map_test.cpp
    src/set_test.cpp
    src/string_test.cpp
    src/string_utility_test.cpp
    src/array_test.cpp
    src/option_test.cpp
    src/unique_ptr_test.cpp
    src/thread_test.cpp
    src/mutex_test.cpp
    src/atomic_test.cpp
    src/queue_test.cpp
    src/rc_ptr_test.cpp
    src/cmath_test.cpp
    src/span_test.cpp
    src/function_test.cpp
)

# Core (lib/core) tests
set(DXRT_CORE_TEST_SOURCES
    src/buffer_test.cpp
    src/mpsc_queue_test.cpp
    src/executor_test.cpp
    src/segment_input_test.cpp
)

# Node/module tests
set(DXRT_MODULE_TEST_SOURCES
    src/external_node_test.cpp
    src/template_node_instantiation_test.cpp
)

# Pipeline tests
set(DXRT_PIPELINE_TEST_SOURCES
    src/pipeline/message_test.cpp
    src/pipeline/chain_segment_test.cpp
    src/pipeline/manager_test.cpp
    src/pipeline/tap_test.cpp
    src/pipeline/test_message_router.cpp
    src/stream_link_test.cpp
)

# ShmLink exists on Zephyr (CONFIG_SPSC_PBUF is set in tests/prj.conf) and POSIX
if(DXRT_PLATFORM STREQUAL "zephyr" OR DXRT_PLATFORM STREQUAL "posix")
    list(APPEND DXRT_PIPELINE_TEST_SOURCES src/shm_link_test.cpp)
    set(DXRT_SHM_TEST_MODULES shm_link)
endif()

# Core test sources (always included)
set(DXRT_TEST_SOURCES
    ${DXRT_ATL_TEST_SOURCES}
    ${DXRT_CORE_TEST_SOURCES}
    ${DXRT_MODULE_TEST_SOURCES}
    ${DXRT_PIPELINE_TEST_SOURCES}
)

register_module(
    NAME test_unit
    SOURCES ${DXRT_TEST_SOURCES}
    HEADERS
        src/pipeline/mock_node.hpp
        src/pipeline/mock_message_link.hpp
        src/pipeline/test_helpers.hpp
    MODULE_DEPENDENCIES
        stream_transport
        thread_per_task_executor
        counter
        sinewave
        external_node
        ${DXRT_SHM_TEST_MODULES}
)
