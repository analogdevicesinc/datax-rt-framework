# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause


set(DXRT_TEST_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR})

dxrt_load_components(testing)
if (DXRT_WITH_TESTS)
    add_subdirectory(unit)
    add_subdirectory(integration)
endif()

if(DXRT_WITH_CMAKE_TESTS)
    add_subdirectory(${DataxRtFramework_SOURCE_DIR}/tests/cmake)
endif()

if(DXRT_PLATFORM STREQUAL "zephyr" AND DXRT_WITH_TESTS)
    find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

    target_link_libraries(app PRIVATE
        dxrt_core
        dxrt::test_main
        dxrt::test_validators
        dxrt::test_integration
        ${TEST_INTEGRATION_DEPENDENCIES}
        dxrt::test_unit
    )
    target_include_directories(app PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${DataxRtFramework_SOURCE_DIR}/lib/modules
    )
    # The target under test brings its runtime stubs with its own module.
    if(TARGET dxrt::target)
        target_link_libraries(app PRIVATE dxrt::target)
    endif()

    # The target decides how the application runs: see dxrt_test_include_target_support().
    dxrt_test_include_target_support(app)

elseif(DXRT_WITH_TESTS)
    if(DXRT_PLATFORM STREQUAL "posix" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        option(DXRT_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" ON)
        if(DXRT_ENABLE_SANITIZERS)
            set(DXRT_SANITIZER_FLAGS -fsanitize=address,undefined -fno-omit-frame-pointer)
            set(DXRT_SANITIZER_LINK_FLAGS -fsanitize=address,undefined)
        endif()
    endif()

    add_executable(dxrt_tests)
    target_link_libraries(dxrt_tests PRIVATE
        dxrt_core
        dxrt::test_main
        dxrt::test_validators
        dxrt::test_integration
        ${TEST_INTEGRATION_DEPENDENCIES}
        dxrt::test_unit
    )

    target_include_directories(dxrt_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${DXRT_TEST_INCLUDE_DIR}
        ${DataxRtFramework_SOURCE_DIR}/lib/modules
    )
    dxrt_discover_tests(dxrt_tests TEST_TIMEOUT 30)

    if(DXRT_SANITIZER_FLAGS)
        target_compile_options(dxrt_tests PRIVATE ${DXRT_SANITIZER_FLAGS})
        target_link_options(dxrt_tests PRIVATE ${DXRT_SANITIZER_LINK_FLAGS})
    endif()

    if(DXRT_PLATFORM STREQUAL "posix")
        target_link_libraries(dxrt_tests PRIVATE pthread)
    endif()
endif()
