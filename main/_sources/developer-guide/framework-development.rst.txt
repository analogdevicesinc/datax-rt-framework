.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _framework-development:

Set Up and Build a Framework Checkout
=====================================

.. description::
   Prepare a framework checkout, build it for the host or an embedded target,
   and find where to go next.

Use this guide to prepare a framework checkout, build it for the host or an
embedded target, and find where to go next. It is for
contributors changing the framework itself. For source-tree organization and
architecture, see :doc:`../explanation/repository-layout`,
:doc:`../explanation/build-system`, :doc:`../explanation/atl`, and
:doc:`../explanation/platform-abstraction`.

Prerequisites
-------------

* Strong C++20 knowledge (templates, concepts, constexpr, move semantics).
* Familiarity with CMake 3.31+ and the Ninja build system.
* Git, and a clone of the framework repository. Run the commands from its
  root directory.
* For embedded targets: an activated :cim:`CIM <#>` workspace (see
  :ref:`cim-activate-workspace`).

Steps
-----

#. Create a contributor branch based on ``main``. Repository conventions are
   listed in :doc:`../reference/coding-standards`.

#. Set the checkout variable from the framework root, so the build tree is
   placed under the checkout:

   .. shell::

      $export DATAX_RT_FRAMEWORK_ROOT="$PWD"

   The command prints nothing.

#. Build and test for the host with the ``tests-linux`` workflow. The commands
   and the expected result are in :ref:`run-framework-tests-host`. The host
   build does not require a workspace.

#. Check the C++ files you changed with clang-tidy. The repository scripts
   check only the files that differ from ``origin/main``:

   .. shell::

      $./scripts/get-pr-files.sh clang-tidy origin/main | \
          ./scripts/run-clang-tidy.sh --check --fromstdin -

   The command lists the findings, or prints none when the files are clean.
   Replace ``--check`` with ``--fix`` to apply the available fixes.

#. For an embedded target, activate the CIM workspace first (see
   :ref:`cim-activate-workspace`). Each example is its own CMake project, so
   run its workflow preset from the example directory. Use a preset listed in
   the example's ``CMakePresets.json``; this one uses ``maxim-no-os-demo``:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/no_os_demo"
      $cmake --workflow --preset maxim-no-os-demo

   CMake configures the example and builds its firmware image. This preset and
   the corresponding workspace Make command use the same binary directory;
   see :ref:`cmake-build-directories` before switching entry points or cached
   inputs.

   Hardware-specific test presets are owned and documented by extension
   packages; see :ref:`package-documentation`.

Verify
------

The host workflow ends with the CTest summary ``100% tests passed``. Every
workflow places its build tree in ``build/<preset>`` under
``$DATAX_RT_FRAMEWORK_ROOT``, so the host build is in ``build/tests-linux``. An
embedded workflow ends without a CMake error and leaves its build tree in
``build/<preset>``.

Next Steps
----------

* :doc:`run-framework-tests`: run individual test cases and the CMake behavior
  tests.
* :doc:`adding-nodes` and the tested :doc:`../examples/custom-node` tutorial:
  add a node.
* :doc:`../explanation/build-system`: how modules are registered with the
  build.
* :doc:`../explanation/pipeline-architecture`: pipeline, chain, executor, and
  message-link concepts.
* :doc:`../reference/coding-standards` and :doc:`../reference/testing`: coding
  conventions, test frameworks, validators, and test support.
* :doc:`../reference/logging` and :doc:`../reference/component-yaml-syntax`:
  the logging API and the component descriptor syntax.
* :doc:`documentation`: build the documentation after a change.
