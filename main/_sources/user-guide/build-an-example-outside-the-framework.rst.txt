.. doc-type: how-to; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-build-example-outside-framework:

Build an Example Outside the Framework
======================================

.. description::

   Copy a framework example to a directory of your own and build it against
   the framework checkout, without the workspace Makefile or presets.

This guide is for application developers and integrators who want to start an
application from a framework example. At the end, the copy builds from your
own directory and the framework stays a separate dependency. The steps use
:file:`examples/host_posix`; the other examples differ only as noted.

Prerequisites
-------------

* A framework checkout. Activating a workspace sets
  :envvar:`DATAX_RT_FRAMEWORK_ROOT` to it; see
  :ref:`cim-activate-workspace`. Without a workspace, export the variable
  yourself and keep the tools the example needs on your path.
* CMake 3.31 or later, Ninja or Make, and a C++20 compiler for a host
  example. A cross-built example also needs the toolchain and SDK that its
  tutorial lists, which an activated workspace supplies.

Steps
-----

#. Copy the entire example directory to a directory of your choice. The
   build needs :file:`CMakeLists.txt` and the example's sources
   (:file:`src/`, or :file:`main.cpp` at the top level for ``conv1d_node``),
   plus any data files the example's tutorial names, such as :file:`mosaic/`
   and :file:`golden.h` for ``conv1d_node``. A Zephyr example (``iio_demo``,
   ``conv1d_node``) also needs :file:`prj.conf` and :file:`boards/`.
   :file:`cim.mk` and :file:`CMakePresets.json` are not needed. The
   multi-board ``e8_*`` examples need more files; follow their READMEs
   instead.

   .. shell::

      $cp -r "$DATAX_RT_FRAMEWORK_ROOT/examples/host_posix" ~/my-host-posix
      $cd ~/my-host-posix

#. In an activated workspace, skip this step: activation already puts the
   framework on the CMake search path. Otherwise add the framework's
   :file:`cmake/` directory to :envvar:`CMAKE_PREFIX_PATH` so that
   ``find_package(DataxRtFramework 0.4.0 REQUIRED)`` in the example finds
   :file:`DataxRtFrameworkConfig.cmake`. The export keeps any search paths
   that are already set.

   .. shell::

      $export CMAKE_PREFIX_PATH="$DATAX_RT_FRAMEWORK_ROOT/cmake${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"

#. Configure a fresh build directory and build:

   .. shell::

      $cmake -S . -B build
      $cmake --build build

#. Run the application, or flash it when the example targets hardware:

   .. tab-set::

      .. tab-item:: Host example

         .. shell::

            $./build/app

      .. tab-item:: Hardware example

         ``iio_demo`` and ``no_os_demo`` build firmware. Building
         ``dxrt_flash`` writes the image to the connected board.

         .. shell::

            $cmake --build build --target dxrt_flash

Verify
------

For ``host_posix``, the build ends with ``Built target app`` and the
application exits with status 0 after printing the chain-switching messages
of its tutorial, ending with:

.. code-block:: text

   === All chain switching complete, shutting down ===
   Done!

If the :file:`cmake/` directory is not on :envvar:`CMAKE_PREFIX_PATH`, the
configure step stops with ``Could not find a package configuration file
provided by "DataxRtFramework"``.

When you switch to another framework checkout, use a fresh build directory:
CMake caches the located package configuration, so changing the search path
alone can leave the build using the previous checkout. The same rule applies
when changing the generator, target, toolchain, or cached package path; see
:ref:`cmake-build-directories` for the reset options.

Next Steps
----------

* :doc:`/reference/workspace/commands`: build the same examples with the
  workspace Makefile and the generic ``sdk-*`` commands.
* :ref:`cim-use-own-framework-checkout`: build against local framework
  changes with workspace-managed dependencies.
* :doc:`/reference/environment-variables`: the variables that locate the
  framework and its packages.
* :doc:`/explanation/target-resolution`: how the build freezes its inputs at
  ``find_package``.
