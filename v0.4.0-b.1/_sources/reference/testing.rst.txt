.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _testing-reference:

Testing
=======

.. description::

   The test layers, assertion API, validators, CMake support, target-specific
   test support, and source layout of the framework test suite.

This page records the framework's test layers, assertion API, validators,
target-specific support, and source layout, for contributors. To configure and
run the suites, see :doc:`../developer-guide/run-framework-tests`.

The test suite is organized in two layers that share a lightweight custom test
framework and produce a single test binary (``dxrt_tests``).

.. list-table::
   :header-rows: 1
   :widths: 20 25 55

   * - Layer
     - Location
     - Purpose
   * - **Unit**
     - ``tests/unit/src/``
     - Test ATL containers, algorithms, and core types in isolation
   * - **Integration**
     - ``tests/integration/``
     - Validate signal processing nodes in realistic chains

Test Framework
--------------

The framework lives in ``tests/framework/`` and provides:

* **TEST_CASE(name)** -- declares and auto-registers a test function.
* **Assertion macros** -- ``ASSERT_TRUE``, ``ASSERT_FALSE``, ``ASSERT_EQ``,
  ``ASSERT_NE``, ``ASSERT_LT``, ``ASSERT_LE``, ``ASSERT_GT``, ``ASSERT_GE``,
  ``ASSERT_APPROX_EQ``, ``ASSERT_NULL``, ``ASSERT_NOT_NULL``.
* **Lifecycle helpers** -- ``Tracked``, ``TrackedNoCopy``, ``MoveOnly`` for
  testing container move/copy semantics.

Assertions print the failing expression, file, line, and values, then call
``abort()``, so the first failing assertion stops the test binary, including
any helper or worker thread that triggered it. With per-case CTest registration
on the host, that stops only the failing case. No ``main()`` is needed; tests
auto-register and run from ``tests/main.cpp``.

On the host, the test binary accepts two options:

* ``--list-tests`` prints the registered test names and fails when none are
  registered.
* ``--filter=<name>`` runs only the test with that exact name and fails when no
  test matches.

A run with no registered tests fails, so an empty or misconfigured suite is not
reported as a pass.

CMake Support
*************

``cmake/modules/testing.cmake`` provides the CMake side. Request the
``testing`` component of the package to get it:

.. code-block:: cmake

   find_package(DataxRtFramework 0.4 CONFIG REQUIRED COMPONENTS testing)

Each component declares its dependencies, so standalone ones never load the
rest:

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Component
     - Provides
   * - ``atl``
     - ``dxrt::atl``. Needs no platform, target or toolchain.
   * - ``platform``
     - Validates ``DXRT_PLATFORM`` and ``DXRT_LOG_LEVEL``. Standalone.
   * - ``target``
     - Resolves ``DXRT_TARGET``, the toolchain and Zephyr setup. Needs
       ``platform``.
   * - ``core``
     - ``dxrt::core``, the platform layer and SoC abstractions. Needs ``atl``
       and ``target``.
   * - ``components``
     - ``dxrt::components`` and every ``dxrt::<module>``. Needs ``core``.
   * - ``testing``
     - ``dxrt::testing``, ``dxrt::test_framework``, ``dxrt::test_main`` and
       ``dxrt::test_validators``. Needs ``core``.

One entry loads them: ``dxrt_load_framework([<component>...])`` from
``cmake/dxrt_default.cmake``, used by the root project and by the package
Config alike (see ``cmake/modules/components.cmake`` for the component model;
the per-component implementations are private to
``cmake/modules/components/``). Without components it loads every component
except ``testing``. Already loaded components are skipped, so a later call can
add more. ``dxrt_components_loaded(<var> [<component>...])`` reports whether
components are loaded; code that may run before the framework files are
included reads the global property ``DXRT_LOADED_<component>`` instead.

The ``testing`` component calls ``dxrt_test_add_support()``, which defines the
``INTERFACE`` targets ``dxrt::test_framework`` (runner and headers),
``dxrt::test_main`` (the runner's ``main()``), ``dxrt::test_validators``
(``ValidatorNode`` and the built-in validators) and ``dxrt::testing`` (links
the last two).

* ``dxrt_discover_tests(<target> [TEST_TIMEOUT <seconds>])`` runs ``<target>
  --list-tests`` after each build and registers one CTest entry per case.
  Cross-compiled targets are skipped.
* ``dxrt_test_include_target_support(<application>)`` lets the selected target
  adapt the framework's own test application; see
  :ref:`testing-target-support`.

.. code-block:: cmake

   add_executable(my_tests my_test.cpp)
   target_link_libraries(my_tests PRIVATE dxrt::testing)
   dxrt_discover_tests(my_tests TEST_TIMEOUT 30)

.. code-block:: cpp

   #include "test_entry.hpp"

   using namespace testing;

   TEST_CASE(my_feature_works)
   {
       int result = 2 + 2;
       ASSERT_EQ(result, 4);
   }

Unit Tests
----------

Unit test sources are grouped by module in ``tests/unit/src/`` and listed in
``tests/unit/CMakeLists.txt``. They use ``TEST_CASE`` and the assertion macros
provided by the test framework.

Integration Tests
-----------------

Integration tests use the **ValidatorNode** pattern: signal processing nodes
produce data, and a ``ValidatorNode`` at the end (or middle) of the chain runs
one or more validators against the output buffer.

.. code-block:: text

   Signal Source --> Processing Node(s) --> ValidatorNode
                                                 |
                                       +---------+---------+
                                       v         v         v
                                   Validator1 Validator2 Validator3
                                       |         |         |
                                       +---------+---------+
                                                 v
                                            TestResults

ValidatorNode Modes
*******************

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Mode
     - Behavior
   * - ``TERMINAL``
     - Consumes the buffer (sink node). Use at the end of a chain.
   * - ``PASSTHROUGH``
     - Validates then forwards the buffer unchanged. Use for inline validation
       mid-chain.

Available Validators
********************

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Validator
     - Purpose
   * - ``BufferIntegrityValidator``
     - Checks for NaN, Inf, and out-of-range sample values
   * - ``SineWaveValidator``
     - Validates sine frequency via zero-crossing analysis
   * - ``GainValidator``
     - Compares output against a reference buffer for expected gain ratio
   * - ``DataComparisonValidator``
     - Sample-by-sample comparison against a reference buffer
   * - ``FFTPeakBinValidator``
     - Verifies the FFT peak is at the expected frequency bin
   * - ``FFTDCDominanceValidator``
     - Verifies DC bin dominance and SNR in the magnitude spectrum
   * - ``FFTWindowValidator``
     - Validates spectral properties for a given window type

Validator headers live in ``tests/integration/validators/``.

Integration Test Example
************************

A test configures the nodes in chain order, polls each one, and asserts on
the validators of the final node. This sketch uses a sine source, a gain node,
and a terminal ``ValidatorNode``:

.. code-block:: cpp

   TEST_CASE(sine_through_gain_chain)
   {
       SineWaveNode<float> sine(1, "sine");
       GainNodeBase<float> gain(2, "gain_2x");
       ValidatorNode vnode(3, "validate", ValidatorNode::Mode::TERMINAL,
                           ValidatorNode::ReportLevel::DETAILED);
       vnode.add_validator(
           atl::make_unique<BufferIntegrityValidator>(-2.5f, 2.5f));
       // set_param() calls and configure(prev->get_output(), {}) elided
       sine.poll();
       gain.poll();
       vnode.poll();
       ASSERT_TRUE(vnode.all_tests_passed());
   }

Integration test sources are listed in ``tests/integration/CMakeLists.txt``.

.. _testing-target-support:

Target-Specific Test Support
----------------------------

The framework tests are built for whatever target is selected, but running them
can need more than the common libraries: extra sources, a simulator that a
CTest fixture starts and stops, a command that loads the image. The target
supplies that in ``test_support.cmake``, next to its ``soc.yaml`` in
``DXRT_SOC_DIR``, and ``tests/CMakeLists.txt`` calls
``dxrt_test_include_target_support(app)`` once the application and its
libraries are set up. The call is made only for Zephyr builds. The command
includes the file if it exists and does nothing otherwise, so the framework
tests name no target or package.

The test application links ``dxrt::target`` when the target defines it, so
runtime stubs belong to the target's own module. ``test_support.cmake`` only
adds test-only wiring: virtual-platform fixtures, an emulator command and
environment.

The file runs in the directory of the tests with ``DXRT_TEST_APPLICATION`` set
to the application target and ``CMAKE_CURRENT_LIST_DIR`` pointing at the SoC
directory. It is included inside a function, so a plain ``set()`` stays local
to the file and is not visible to the caller. It contributes with
``target_sources()``, ``target_link_libraries()`` and ``add_test()``, and may
``return()`` when the build does not apply (for example when no subsystem is
selected).

The file must register the test runner itself with ``add_test()``. The
framework registers no CTest entry for the Zephyr test application, and
``dxrt_discover_tests()`` skips cross-compiled targets because they cannot run
on the build host.

.. code-block:: cmake
   :caption: <soc dir>/test_support.cmake

   add_test(NAME sim_start COMMAND bash ${CMAKE_CURRENT_LIST_DIR}/scripts/start_sim.sh)
   set_tests_properties(sim_start PROPERTIES FIXTURES_SETUP SIM)
   add_test(NAME dxrt_tests COMMAND ${CMAKE_CURRENT_LIST_DIR}/scripts/run.sh
       ${CMAKE_BINARY_DIR}/zephyr/zephyr.hex)
   set_tests_properties(dxrt_tests PROPERTIES FIXTURES_REQUIRED SIM)

CMake Behavior Tests
--------------------

Behavior that only shows from outside the process, such as the diagnostic of a
``FATAL_ERROR`` or the targets a ``find_package()`` call defines, is tested
under ``tests/cmake/<suite>/``. The ``cmake-tests-linux`` workflow runs these
suites; invocation details are in
:doc:`../developer-guide/run-framework-tests`. The suites are plain CTest
cases of the project in ``tests/cmake/``; no helper registers them.

Case Registration
*****************

``tests/cmake/CMakeLists.txt`` defines the project ``dxrt_cmake_tests``
(language ``NONE``), includes ``CTest``, sets the variables below, and adds
the suites ``dxrt_get``, ``register_module``, ``noos`` and
``package_discovery`` with ``add_subdirectory()``.

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Variable
     - Value
   * - ``DXRT_CMAKE_TEST_PROJECT_ROOT``
     - ``DataxRtFramework_SOURCE_DIR`` when it is defined and not empty,
       otherwise the framework root two levels above ``tests/cmake/``.
   * - ``DXRT_CMAKE_TEST_BUILD_ROOT``
     - ``<build dir>/cases``; the root of the per-case build directories.
   * - ``DXRT_CMAKE_TEST_PRELUDE``
     - ``tests/cmake/common/prelude.cmake``.

Each suite has a ``CMakeLists.txt`` that calls ``add_test()`` and names its
cases ``<suite>.<scenario>``. Three forms occur:

.. list-table::
   :header-rows: 1
   :widths: 25 40 35

   * - Form
     - Command of the case
     - Used by
   * - Script scenario
     - ``cmake -DDXRT_CMAKE_TEST_PRELUDE=<prelude> -P <scenario>.cmake``; the
       script starts with ``include("${DXRT_CMAKE_TEST_PRELUDE}")``.
     - ``dxrt_get``
   * - Script scenario with case variables
     - ``cmake -DFRAMEWORK_ROOT=<root> -DCASE_DIR=<build root>/<suite>/<case>
       [-D<NAME>=<value>] -P <scenario>.cmake``; ``discovery.cmake`` and
       ``reconfigure.cmake`` configure a generated project and check with
       ``message(FATAL_ERROR)``.
     - ``package_discovery``
   * - Fixture project
     - ``cmake -S <fixture> -B <build dir> -DPROJECT_ROOT=<root>`` for
       ``noos``, or ``bash common/run_test.sh`` for ``register_module``; the
       ``noos`` fixture ``downloads_sources`` includes
       ``common/assertions.cmake``, the ``register_module`` fixtures include
       ``modules/utils`` and check with ``message(FATAL_ERROR)``.
     - ``noos``, ``register_module``

A case passes when its command exits with status 0. Nothing in
``tests/cmake/CMakeLists.txt`` or in the suites matches the output of a case
or expects a failing exit status.

``common/run_test.sh``
**********************

.. code-block:: text

   run_test.sh <test-name> <source-dir> <build-dir> <project-root>

Configures and builds a fixture project. The script runs with ``set -euo
pipefail``.

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Step
     - Behavior
   * - Arguments
     - Exactly four are required; otherwise it prints the usage line to
       stderr and exits with status 2. ``<test-name>`` is accepted and not
       used by the script.
   * - Clean
     - Removes ``<build-dir>`` with ``rm -rf``.
   * - Configure
     - ``cmake -S <source-dir> -B <build-dir> -DPROJECT_ROOT=<project-root>``.
   * - Build
     - ``cmake --build <build-dir>``.

The script exits with the status of the first command that fails.

``common/prelude.cmake``
************************

Setup for script-mode scenarios. It calls ``cmake_minimum_required(VERSION
3.31)``, sets ``PROJECT_ROOT`` to the framework root (three levels above
``common/``), appends ``<PROJECT_ROOT>/cmake`` to ``CMAKE_MODULE_PATH``,
includes ``modules/utils`` and then ``common/assertions.cmake``. A scenario
includes it through ``DXRT_CMAKE_TEST_PRELUDE``, so it does not depend on the
directory of the scenario.

Assertion Helpers
*****************

``common/assertions.cmake`` defines three functions. On a failed check each
one calls ``message(SEND_ERROR "<context>: <detail>")`` and then
``cmake_language(EXIT 1)``. In script mode (``cmake -P``) the process prints
the error and exits with status 1. In a fixture project,
``cmake_language(EXIT)`` is not allowed outside script mode, so the configure
step reports a second error and fails, also with status 1. A passing check
produces no output.

.. list-table::
   :header-rows: 1
   :widths: 40 30 30

   * - Signature
     - Passes when
     - Failure message
   * - ``assert_equal(<actual> <expected> <context>)``
     - The two values are equal as strings (``STREQUAL``).
     - ``<context>: expected '<expected>', got '<actual>'``
   * - ``assert_list_equal(<variable_name> <expected> <context>)``
     - The value of the variable named by ``<variable_name>`` equals
       ``<expected>`` as a string. A list is compared in its ``;``-joined
       form.
     - ``<context>: expected '<expected>', got '<value>'``
   * - ``assert_contains(<haystack> <needle> <context>)``
     - ``<needle>`` occurs in ``<haystack>`` (``string(FIND)``).
     - ``<context>: expected to find '<needle>' in '<haystack>'``

``assert_equal`` takes the values themselves; ``assert_list_equal`` takes the
name of a variable.

Directory Layout
----------------

.. code-block:: text

   tests/
     main.cpp                             # Entry point
     framework/
       framework.hpp                      # TEST_CASE, ASSERT_* macros
       framework.cpp                      # Test runner implementation
       test_entry.hpp                     # Convenience include
       test_utilities.hpp/.cpp            # Lifecycle helpers
       mocks/                             # Mock headers
     unit/
       CMakeLists.txt
       src/
         buffer_test.cpp                  # One file per module
         vector_test.cpp
         ...
     integration/
       CMakeLists.txt
       validator_node.hpp/.cpp            # ValidatorNode + ValidatorBase
       validator_node_test.cpp            # ValidatorNode self-tests
       validators/
         buffer_integrity_validator.hpp
         sinewave_validator.hpp
         gain_validator.hpp
         data_comparison_validator.hpp
         fft_peak_bin_validator.hpp
         fft_dc_dominance_validator.hpp
         fft_window_validator.hpp

Related
-------

* :doc:`../developer-guide/run-framework-tests`: the run commands.
* :doc:`../explanation/build-system`: the CMake module model.
* :doc:`coding-standards`: the C++ conventions that tests follow.
