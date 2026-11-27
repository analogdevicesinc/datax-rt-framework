.. doc-type: how-to; audience: integrator, app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-add-example:

Add an Example to a Package
===========================

.. description::

   Add an example application to a package so that it builds from its own
   directory and appears in the workspace commands.

This guide shows integrators how to add an example application to a package
so that it builds from its own directory and appears in the workspace
commands. Use it when the package should ship a runnable demonstration.

The steps use the package ``acme``, the example ``scale_demo``, and the target
``acme_evk/acme100/m0``.

Prerequisites
-------------

* A package with a module and a target; see :ref:`package-create` and
  :ref:`package-add-target`.
* An activated workspace, which sets :envvar:`DATAX_RT_FRAMEWORK_ROOT` (see
  :doc:`/user-guide/workspace/activate-workspace`).
* The package directory is listed in :envvar:`DATAX_RT_PACKAGE_PATH`; see
  :ref:`package-discovery`.

Steps
-----

#. Create ``acme/examples/scale_demo/`` with a ``src/`` directory for the
   application sources.

#. Write ``CMakeLists.txt``. Set the package inputs and the framework
   required package ids before ``find_package()``, and call ``find_package()``
   before ``project()``. The first ``find_package(DataxRtFramework)`` freezes
   ``DXRT_TARGET``, ``DXRT_PLATFORM``, and ``DXRT_REQUIRED_PACKAGE_IDS``;
   changing one later stops configure.

   .. code-block:: cmake

      cmake_minimum_required(VERSION 3.31)

      set(DXRT_PLATFORM "zephyr" CACHE STRING "DataX-RT platform")
      set(DXRT_TARGET "acme_evk/acme100/m0" CACHE STRING "DataX-RT target")

      list(APPEND DXRT_REQUIRED_PACKAGE_IDS acme)

      find_package(DataxRtFramework 0.4 CONFIG REQUIRED)
      project(scale_demo LANGUAGES CXX C)

      target_sources(app PRIVATE src/main.cpp)
      target_link_libraries(app PRIVATE acme::scale)

   Zephyr provides the ``app`` target. For a POSIX or no-OS example, call
   ``add_executable()`` instead.

   The file sets no search paths. The activated workspace puts the framework
   on ``CMAKE_PREFIX_PATH``, and the package comes from
   ``DATAX_RT_PACKAGE_PATH`` (the preset sets it; the workspace environment
   provides it otherwise).

#. Add ``CMakePresets.json``. Include the framework preset files, inherit
   ``base``, and set the target and platform.

   .. code-block:: json

      {
          "version": 10,
          "include": [
              "$penv{DATAX_RT_FRAMEWORK_ROOT}/cmake/presets/base.json",
              "$penv{DATAX_RT_FRAMEWORK_ROOT}/cmake/presets/logging.json"
          ],
          "configurePresets": [
              {
                  "name": "acme-scale-demo",
                  "inherits": ["base", "log-info"],
                  "cacheVariables": {
                      "DXRT_TARGET": "acme_evk/acme100/m0",
                      "DXRT_PLATFORM": "zephyr",
                      "DATAX_RT_PACKAGE_PATH": "${fileDir}/../..",
                      "DXRT_REQUIRED_PACKAGE_IDS": "acme"
                  }
              }
          ],
          "buildPresets": [
              {
                  "name": "acme-scale-demo",
                  "configurePreset": "acme-scale-demo",
                  "jobs": 0
              }
          ],
          "workflowPresets": [
              {
                  "name": "acme-scale-demo",
                  "steps": [
                      { "type": "configure", "name": "acme-scale-demo" },
                      { "type": "build", "name": "acme-scale-demo" }
                  ]
              }
          ]
      }

   The preset name is also the build directory name, ``build/<preset>``.
   Preset names must be unique across the framework and all packages, because
   CI runs every workflow it finds.

#. Add ``cim.mk`` so the workspace commands drive the example. The workspace
   includes the file of every directory under ``<package>/examples/``; see
   :doc:`/reference/workspace/commands` for the commands it must define.
   Configure with plain ``cmake -S`` and ``-B``, not ``--preset`` or
   ``--workflow``, and keep the build directory equal to the preset name.
   Leave generator selection to CMake. The development container sets
   :envvar:`CMAKE_GENERATOR` for consistency with the presets.
   Check that the binary exists with ``HAS_BIN``, a helper from
   ``datax-rt-framework.mk``, and probe for ``dxrt_flash`` before calling it,
   because only some targets define it.

   .. note::

      The recipe lines below are indented with spaces for display only: start
      each one with a tab.

   .. code-block:: make

      SCALE_DEMO_DIR := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
      # The preset name is also the build directory name.
      SCALE_DEMO_PRESET := acme-scale-demo
      SCALE_DEMO_BUILD := $(DATAX_RT_FRAMEWORK_ROOT)/build/$(SCALE_DEMO_PRESET)
      SCALE_DEMO_BIN := $(SCALE_DEMO_BUILD)/zephyr/zephyr.elf

      .PHONY: scale_demo scale_demo-build scale_demo-flash scale_demo-clean \
              scale_demo-run scale_demo-help

      scale_demo: scale_demo-run

      scale_demo-help:
          @echo "scale_demo: scale an input stream on acme100/m0"

      scale_demo-build:
          cmake -S "$(SCALE_DEMO_DIR)" -B "$(SCALE_DEMO_BUILD)"
          cmake --build "$(SCALE_DEMO_BUILD)"

      scale_demo-flash:
          @if ! $(call HAS_BIN,$(SCALE_DEMO_BIN)); then \
            echo "[scale_demo] Error: run 'make scale_demo-build' first" >&2; \
            exit 1; \
          elif cmake --build "$(SCALE_DEMO_BUILD)" --target help | grep -qw dxrt_flash; then \
            cmake --build "$(SCALE_DEMO_BUILD)" --target dxrt_flash; \
          else \
            echo "[scale_demo] No flash target available"; \
          fi

      scale_demo-clean:
          @rm -rf "$(SCALE_DEMO_BUILD)"

      scale_demo-run:
          $(MAKE) --no-print-directory scale_demo-build
          $(MAKE) --no-print-directory scale_demo-flash

   Add a ``scale_demo-pre-flash`` target in the same way when the board needs
   a preparation step.

   The preset and Make recipe now select the same source tree and build
   directory. Workspace Make and CI discover the example's own ``cim.mk`` and
   preset file. Keep the preset discoverable in the package's developer
   inventory, but never use an aggregate preset file from ``cim.mk``:

   .. code-block:: json

      {
          "version": 10,
          "include": ["scale_demo/CMakePresets.json"]
      }

   Add that file to ``acme/examples/CMakePresets.json`` and keep
   ``acme/CMakePresets.json`` including the examples aggregate. Run workflows
   from ``acme/examples/scale_demo``; use the aggregate files for listing and
   development inventory, not as another executable source project. See
   :ref:`cmake-build-directories` before changing the generator or any cached
   input in an existing binary directory.

Verify
------

#. Build the example from its directory.

   .. shell::

      $cd acme/examples/scale_demo
      $cmake --workflow --preset acme-scale-demo

   The configure and the build both finish without an error.

#. Check that the workspace sees it, from the workspace root:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_WORKSPACE"
      $make sdk-help

   The output lists ``scale_demo``. ``make sdk-build DXRT_EXAMPLE=scale_demo``
   builds it; the target comes from the defaults in the example's
   ``CMakeLists.txt``, not from the preset.

Next Steps
----------

* :ref:`package-test`: run the framework tests against the package.
* :doc:`/reference/workspace/commands`: the generic ``sdk-*`` commands that
  build the example.
* :doc:`/user-guide/build-an-example-outside-the-framework`: build an example
  from a copy outside the framework tree.
