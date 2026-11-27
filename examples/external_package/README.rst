.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-first-external-package:

Build Your First External Package
=================================

.. description::

   Copy a starter package, build its example with plain CMake, and see how a
   package root and an example's CMake project fit together.

What You Will Build
-------------------

In this tutorial, you will copy a small starter package and build and run its
example with plain CMake commands. At the end, the program prints ``Hello from
my external package!``. Along the way, you will see how a package root and an
example's CMake project fit together.

Before You Begin
----------------

* An activated workspace, as described in `Activate the Workspace`_. The
  commands use its framework checkout, ``$DATAX_RT_FRAMEWORK_ROOT``, which
  contains ``examples/external_package``.

Copy, Build, and Run the Package
--------------------------------

Follow the numbered sequence in the same shell:

#. **Copy the starter package.**

   Copy the starter from the framework checkout to ``~/my-first-package``,
   outside the workspace. That directory must not already exist.

   .. shell::

      $mkdir ~/my-first-package && cp -R "$DATAX_RT_FRAMEWORK_ROOT/examples/external_package/." ~/my-first-package/

#. **Inspect the package files.**

   The package root contains |dxrt-package.yaml|, which identifies the package.
   Its ``examples/dummy_example/`` directory contains |CMakeLists.txt| and
   |main.c|. The |cim.mk| file provides optional workspace Make integration;
   CMake does not read it.

   .. shell::

      $find ~/my-first-package -maxdepth 3 -type f | sort

   You see the starter's files, including ``dxrt-package.yaml`` and the files
   under ``examples/dummy_example/``.

#. **Build and run the example.**

   Enter the example directory, configure a build directory, build the
   executable, and run it:

   .. note::

      This direct CMake step is intentional. The copied package is outside
      the activated workspace's package discovery until you explicitly add
      ``~/my-first-package`` to ``DATAX_RT_PACKAGE_PATH``.

   .. shell::

      $cd ~/my-first-package/examples/dummy_example
      $cmake -S . -B build
      $cmake --build build
      $./build/dummy_external_example

   The build output ends with a successful CMake build of
   ``dummy_external_example``. You see:

   .. code-block:: text

      Hello from my external package!

   .. collapsible:: Advanced: Build the copied package through the workspace

      Expose the copied package root before Make parses the workspace
      fragments, build its ``cim.mk`` target, and run the resulting
      executable:

      .. shell::

         $export DATAX_RT_PACKAGE_PATH="$HOME/my-first-package${DATAX_RT_PACKAGE_PATH:+:$DATAX_RT_PACKAGE_PATH}"
         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" dummy_example-build
         $~/my-first-package/examples/dummy_example/build/dummy_external_example

      .. tip::

         To list the copied example's workspace targets, run:

         .. shell::

            $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" dummy_example-help

      Remove ``~/my-first-package`` from ``DATAX_RT_PACKAGE_PATH`` (or start a
      new shell) after deleting the copied package.

#. **Remove the copy.**

   When you are finished, delete it:

   .. shell::

      $rm -r ~/my-first-package

What You Built
--------------

You copied a starter package outside the workspace and built and ran its
example with plain CMake. The program printed its greeting and exited with
status ``0``.

Code Walkthrough
----------------

These optional notes explain why each step worked.

Package Identity: |dxrt-package.yaml|
******************************************************************************

|dxrt-package.yaml| sits at the package root and identifies the package:

.. code-block:: yaml

   name: dummy-external
   version: "0.0.1"
   title: Dummy External Package

Adding the root to ``DATAX_RT_PACKAGE_PATH`` makes it available to framework
package discovery and workspace Make. The CLI reads package descriptors
through other variables. It does not build anything or install
dependencies. The example is a separate CMake project under ``examples/``.
`Package Discovery`_ explains how the framework resolves package roots, which
are named without their ``examples/`` directories:

.. shell::

   $export DATAX_RT_PACKAGE_PATH="$HOME/my-first-package${DATAX_RT_PACKAGE_PATH:+:$DATAX_RT_PACKAGE_PATH}"

The tutorial does not need this export. If you run it, remove the root from
the variable, or open a new shell, after deleting the copy.

Build Configuration: |CMakeLists.txt|
******************************************************************************

|CMakeLists.txt| is an ordinary CMake project with one executable:

.. code-block:: cmake

   project(dummy_external_package_example LANGUAGES C)

   add_executable(dummy_external_example main.c)

``cmake -S . -B build`` reads this file and generates the build system in
``build/``. ``cmake --build build`` compiles |main.c| and links the executable.
The starter needs no framework libraries; an application that uses them would
add ``find_package(DataxRtFramework ...)`` and the required modules. It finds
the framework through ``CMAKE_PREFIX_PATH``, which workspace activation sets.
If ``build/`` is later reused for another source tree, generator, package path,
or target, clean or recreate it first; see the `CMake build directory rule`_.

Program: |main.c|
******************************************************************************

|main.c| prints the greeting and exits with status ``0``.

Next Steps
----------

* `Add Your First Target`_ is the next tutorial: describe a SoC in a package
  and build a host application for it.
* `Use an External Package in a Workspace`_ shows how to expose an existing
  package in your workspace.
* `Package Discovery`_ describes the discovery rules used by CMake and the
  places the CLI reads.
* `Workspace Design`_ explains how the workspace decides which packages
  are visible and what their builds depend on.
* Other ways to build: `Workspace Commands`_ documents how workspace Make finds
  package roots and includes an example's ``cim.mk``.

.. source-link-targets

.. _activate the workspace: ../../targets/datax-rt-framework/doc/activate-workspace.rst

.. _use an external package in a workspace: ../../targets/datax-rt-framework/doc/use-external-package.rst

.. _workspace commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst#package-make-integration

.. _package discovery: ../../doc/reference/package-descriptors/package-discovery.rst

.. _Add Your First Target: ../../doc/examples/first-target.rst

.. _CMake build directory rule: ../../doc/reference/cmake-integration.rst#cmake-build-directories

.. _Workspace Design: ../../targets/datax-rt-framework/doc/workspace-design.rst

.. |dxrt-package.yaml| replace:: `dxrt-package.yaml <dxrt-package.yaml>`__
.. |cim.mk| replace:: `cim.mk <examples/dummy_example/cim.mk>`__
.. |CMakeLists.txt| replace:: `CMakeLists.txt <examples/dummy_example/CMakeLists.txt>`__
.. |main.c| replace:: `main.c <examples/dummy_example/main.c>`__
