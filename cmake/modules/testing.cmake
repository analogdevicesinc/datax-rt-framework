# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

# Test support for framework and package test applications.
#
# Test support is deliberately not registered through register_module(): the
# module registry lists runtime modules, while these targets are development
# infrastructure that package test applications link explicitly.

include_guard(GLOBAL)

#[=======================================================================[.rst:
dxrt_test_add_support
---------------------

Make the framework's test support targets available.

.. code-block:: cmake

   dxrt_test_add_support()

Takes no arguments. Call it after ``find_package(DataxRtFramework)``. Safe to
call more than once in a build.

Defines these ``INTERFACE`` targets:

``dxrt::test_framework``
  The ``TEST_CASE`` / ``ASSERT_*`` runner and its headers.
``dxrt::test_main``
  The runner's ``main()``, including ``--filter`` and ``--list-tests``.
``dxrt::test_validators``
  ``ValidatorNode`` and the built-in validators.
``dxrt::testing``
  Links the three targets above; the target of the ``testing`` package component.
#]=======================================================================]
function(dxrt_test_add_support)
    if(ARGN)
        message(FATAL_ERROR "dxrt_test_add_support: takes no arguments, got: ${ARGN}")
    endif()
    if(TARGET dxrt::test_framework)
        return()
    endif()
    if(NOT TARGET dxrt_core)
        message(FATAL_ERROR
            "dxrt_test_add_support: the framework core is missing; "
            "call find_package(DataxRtFramework) first"
        )
    endif()

    set(tests_dir "${DataxRtFramework_SOURCE_DIR}/tests")

    add_library(dxrt_test_framework INTERFACE)
    add_library(dxrt::test_framework ALIAS dxrt_test_framework)
    target_sources(dxrt_test_framework INTERFACE
        "${tests_dir}/framework/framework.cpp"
        "${tests_dir}/framework/test_utilities.cpp"
    )
    target_sources(dxrt_test_framework PUBLIC
        FILE_SET HEADERS
        BASE_DIRS "${tests_dir}"
        FILES
            "${tests_dir}/framework/framework.hpp"
            "${tests_dir}/framework/test_entry.hpp"
            "${tests_dir}/framework/test_utilities.hpp"
    )
    target_link_libraries(dxrt_test_framework INTERFACE dxrt_core)

    add_library(dxrt_test_main INTERFACE)
    add_library(dxrt::test_main ALIAS dxrt_test_main)
    target_sources(dxrt_test_main INTERFACE "${tests_dir}/main.cpp")
    target_link_libraries(dxrt_test_main INTERFACE dxrt::test_framework)

    add_library(dxrt_test_validators INTERFACE)
    add_library(dxrt::test_validators ALIAS dxrt_test_validators)
    target_sources(dxrt_test_validators INTERFACE
        "${tests_dir}/integration/validator_node.cpp"
    )
    target_sources(dxrt_test_validators PUBLIC
        FILE_SET HEADERS
        BASE_DIRS "${tests_dir}"
        FILES
            "${tests_dir}/integration/validator_node.hpp"
            "${tests_dir}/integration/validators/buffer_integrity_validator.hpp"
            "${tests_dir}/integration/validators/data_comparison_validator.hpp"
            "${tests_dir}/integration/validators/fft_dc_dominance_validator.hpp"
            "${tests_dir}/integration/validators/fft_peak_bin_validator.hpp"
            "${tests_dir}/integration/validators/fft_window_validator.hpp"
            "${tests_dir}/integration/validators/gain_validator.hpp"
            "${tests_dir}/integration/validators/sinewave_validator.hpp"
    )
    target_include_directories(dxrt_test_validators INTERFACE "${tests_dir}/integration")
    target_link_libraries(dxrt_test_validators INTERFACE dxrt::test_framework)

    add_library(dxrt_testing INTERFACE)
    add_library(dxrt::testing ALIAS dxrt_testing)
    target_link_libraries(dxrt_testing INTERFACE
        dxrt::test_main
        dxrt::test_validators
    )
endfunction()

#[=======================================================================[.rst:
dxrt_test_include_target_support
--------------------------------

Let the selected target adapt the framework's test application.

.. code-block:: cmake

   dxrt_test_include_target_support(<application>)

``<application>``
  The target that runs the framework tests. Zephyr builds name it ``app``.

A target that needs more than the common test libraries (extra sources, a runner such as a
virtual platform, CTest fixtures) provides ``test_support.cmake`` next to its ``soc.yaml``, in
``DXRT_SOC_DIR``. This command includes that file if it exists and otherwise does nothing. A
package supplies the file in the SoC directory it contributes, so the framework tests name no
target or package.

The test application links ``dxrt::target`` when the target defines it, so runtime stubs
belong to the target's own module. The support file only adds test-only wiring: virtual-platform
fixtures, an emulator command, environment.

The file runs in the caller's directory with these inputs, in addition to the build variables
such as ``DXRT_TARGET`` and ``DXRT_TARGET_SUBSYSTEM``:

``DXRT_TEST_APPLICATION``
  The ``<application>`` target.
``CMAKE_CURRENT_LIST_DIR``
  The SoC directory, for locating the target's own scripts and sources.

The file contributes with ``target_sources()``, ``target_link_libraries()`` and ``add_test()``
and sets no variable the framework reads. It returns early when the build does not apply, for
example when no subsystem is selected.
#]=======================================================================]
function(dxrt_test_include_target_support application)
    if(ARGN OR NOT application)
        message(FATAL_ERROR
            "dxrt_test_include_target_support: expected exactly one application target")
    endif()
    if(NOT TARGET ${application})
        message(FATAL_ERROR
            "dxrt_test_include_target_support: '${application}' is not a target")
    endif()
    if(NOT DEFINED DXRT_SOC_DIR OR NOT EXISTS "${DXRT_SOC_DIR}/test_support.cmake")
        return()
    endif()

    set(DXRT_TEST_APPLICATION "${application}")
    include("${DXRT_SOC_DIR}/test_support.cmake")
endfunction()

#[=======================================================================[.rst:
dxrt_discover_tests
-------------------

Register one CTest entry per ``TEST_CASE`` in a host test executable, in the
style of CMake's ``gtest_discover_tests()``.

.. code-block:: cmake

   dxrt_discover_tests(<target> [TEST_TIMEOUT <seconds>])

``<target>``
  Executable linked to ``dxrt::test_main``.
``TEST_TIMEOUT <seconds>``
  ``TIMEOUT`` applied to every discovered test.

After each build, runs ``<target> --list-tests`` and registers
``<target> --filter=<case>`` under the plain case name. Cross-compiled
targets cannot run on the build host, so they are skipped with a status
message and keep their own ``add_test()`` registration.
#]=======================================================================]
function(dxrt_discover_tests target)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "TEST_TIMEOUT" "")
    if(arg_UNPARSED_ARGUMENTS OR arg_KEYWORDS_MISSING_VALUES)
        message(FATAL_ERROR
            "dxrt_discover_tests: invalid arguments; "
            "unknown: ${arg_UNPARSED_ARGUMENTS}; "
            "missing values: ${arg_KEYWORDS_MISSING_VALUES}"
        )
    endif()
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "dxrt_discover_tests: '${target}' is not a target")
    endif()
    get_target_property(target_type "${target}" TYPE)
    if(NOT target_type STREQUAL "EXECUTABLE")
        message(FATAL_ERROR "dxrt_discover_tests: '${target}' is not an executable")
    endif()
    if(CMAKE_CROSSCOMPILING)
        message(STATUS "[DXRT] dxrt_discover_tests: skipping cross-compiled '${target}'")
        return()
    endif()

    # CTest includes this file unconditionally, so it must exist before the first build.
    # It is intentionally not a BYPRODUCT: cleaning must not delete it.
    set(ctest_file "${CMAKE_CURRENT_BINARY_DIR}/${target}_discovered_tests.cmake")
    if(NOT EXISTS "${ctest_file}")
        file(WRITE "${ctest_file}" "")
    endif()

    add_custom_command(TARGET "${target}" POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            "-DTEST_EXECUTABLE=$<TARGET_FILE:${target}>"
            "-DCTEST_FILE=${ctest_file}"
            "-DTEST_TIMEOUT=${arg_TEST_TIMEOUT}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/_dxrt_testing_discover.cmake"
        COMMENT "[DXRT] Discovering tests in ${target}"
        VERBATIM
    )
    set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${ctest_file}")
endfunction()
