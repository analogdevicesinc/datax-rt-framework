.. doc-type: how-to; audience: integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-test:

Test a Package
==============

.. description::

   Build and run the framework tests against a package target, and find where
   the package's own checks live.

This guide shows integrators how to build and run the framework tests against
a package target, and where the package's own checks live. Use it when a
package target must pass the framework test suite on its simulator or board.

The steps use the package ``acme`` and the target ``acme_evk/acme100/m0``.

Prerequisites
-------------

* A package target; see :ref:`package-add-target`.
* An activated workspace, so ``DATAX_RT_FRAMEWORK_ROOT`` points at the
  framework; see :ref:`cim-activate-workspace`.
* Optional: the target-support hook; see
  :ref:`testing-target-support`.

Steps
-----

#. Create ``acme/tests/CMakeLists.txt``. The framework ``tests/`` directory
   is the Zephyr application, so the package sets
   ``APPLICATION_SOURCE_DIR`` and then builds the framework as a subproject.

   .. code-block:: cmake

      cmake_minimum_required(VERSION 3.31)

      find_path(DataxRtFramework_DIR
          NAMES DataxRtFrameworkConfig.cmake
          HINTS ${DataxRtFramework_ROOT} ENV DataxRtFramework_ROOT
              ENV DataxRtFramework_DIR ENV DATAX_RT_FRAMEWORK_ROOT
          PATH_SUFFIXES cmake
          REQUIRED
      )
      get_filename_component(_framework_root "${DataxRtFramework_DIR}/.."
          ABSOLUTE)

      if(NOT DXRT_TARGET)
          message(FATAL_ERROR "Set DXRT_TARGET, or use a preset.")
      endif()

      set(APPLICATION_SOURCE_DIR "${_framework_root}/tests")

      # Optional Kconfig fragment named after the target.
      string(REPLACE "/" "_" _board_conf "${DXRT_TARGET}")
      if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/boards/${_board_conf}.conf")
          list(APPEND EXTRA_CONF_FILE
              "${CMAKE_CURRENT_SOURCE_DIR}/boards/${_board_conf}.conf")
      endif()

      list(APPEND DATAX_RT_PACKAGE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/..")
      find_package(DataxRtFramework 0.4 CONFIG REQUIRED)

      project(acme_tests LANGUAGES C CXX)
      enable_testing()
      add_subdirectory("${DataxRtFramework_SOURCE_DIR}"
          "${CMAKE_BINARY_DIR}/framework")

   ``enable_testing()`` here is what lets ``ctest`` find the tests in the
   build directory.

#. Add per-target Kconfig fragments as ``acme/tests/boards/<target>.conf``,
   with ``/`` in the target replaced by ``_``, for example
   ``acme_evk_acme100_m0.conf``. Skip this for targets that need none.

#. Add ``acme/tests/CMakePresets.json`` with one configure, build, test, and
   workflow preset per subsystem. Include the framework ``base.json`` and
   ``logging.json``, and set these cache variables on the configure preset:

   .. code-block:: json

      {
          "name": "tests-m0",
          "inherits": ["base", "log-info"],
          "cacheVariables": {
              "DATAX_RT_PACKAGE_PATH": "${fileDir}/..",
              "DXRT_REQUIRED_PACKAGE_IDS": "acme",
              "DXRT_TARGET": "acme_evk/acme100/m0",
              "DXRT_PLATFORM": "zephyr",
              "DXRT_WITH_TESTS": "ON"
          }
      }

   Set ``"noTestsAction": "error"`` on the test preset, so a run that finds
   no tests fails. Preset names must be unique across the framework and all
   packages.

#. Add ``acme/targets/acme100/test_support.cmake`` to start the simulator or
   load the image and to register the runner with ``add_test()``. The file
   is optional and Zephyr-only; its contract is in
   :ref:`testing-target-support`.

#. Put checks that need no build under ``acme/tests/python/``. They are
   collected by the framework test run only for packages inside the
   framework's ``packages/`` directory. For a package elsewhere, run them
   from the package's own CI.

Verify
------

#. Run the test workflow from the tests directory.

   .. shell::

      $cd acme/tests
      $cmake --workflow --preset tests-m0

   The workflow configures, builds, and runs ``ctest``. A run with no
   registered tests fails. The workflow must run from ``acme/tests`` because
   presets are owned by the source project containing the preset file. A
   passing run ends with the CTest summary:

   .. code-block:: text

      100% tests passed, 0 tests failed out of <n>

Next Steps
----------

* :ref:`package-add-example`: add an example application that uses the
  package.
* :doc:`/reference/testing`: the framework test structure and the target
  test-support hook.
