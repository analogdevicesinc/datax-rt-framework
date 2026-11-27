.. doc-type: explanation; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _build-system:

Framework Build System
======================

.. description::

   Why the framework registers modules as CMake targets and why configuring it
   comes before project(), with the trade-offs of that ordering.

How should an application and the framework's own modules share one build
without each repeating target, toolchain and platform logic? The framework's
:term:`modules <module>` are registered as CMake targets, which lets the
framework and applications select implementations, dependencies, and
platform-specific sources through the build configuration. This page explains
module registration and the reasoning behind the configure lifecycle. The
variables, steps and target names are listed in
:doc:`../reference/cmake-integration`.

Module Registration
-------------------

Each module (such as a node, executor, or message link) is registered with
``register_module()`` in its ``CMakeLists.txt``. The declaration names the
module, identifies its sources and headers, and can declare optional
platform-specific sources, dependencies, and compatibility restrictions:

.. code-block:: cmake

   register_module(
       NAME my_node
       SOURCES src/my_node.cpp
       HEADERS src/my_node.hpp
       ZEPHYR_SOURCES src/zephyr/my_node_zephyr.cpp
       BM_SOURCES src/bm/my_node_bm.cpp
       MODULE_DEPENDENCIES other_module
       DEPENDENCIES external_lib
       REQUIRES_PLATFORM zephyr bm
       COMPATIBILITY_ARCH xtensa
   )

The registration creates a CMake target named ``dxrt::my_node`` by default.
Packages can set ``NAMESPACE`` so their modules are distinct from framework
modules. The target naming rules and framework target examples are in
:ref:`reference-cmake-integration`.
A target can skip a module through compatibility rules; see
:ref:`about-targets-compatibility`.

Why Configure Before ``project()``
----------------------------------

An application calls ``find_package(DataxRtFramework)`` before ``project()``
because what the call decides has to be in place when ``project()`` runs.
The activation step sets ``BOARD``, ``ZEPHYR_EXTRA_MODULES`` and
``CMAKE_TOOLCHAIN_FILE``, and ``project()`` reads them: it loads the toolchain
file and, through it, a vendor SDK that reads the build inputs. The framework's
own targets are the other half. They are created at the end of ``project()``,
once the languages and the toolchain are established, so the framework hooks
that point instead of creating targets earlier.

.. mermaid::

   flowchart LR
      Set["Set DXRT_PLATFORM<br/>and DXRT_TARGET"]
      Find["find_package<br/>(DataxRtFramework)"]
      Proj["project()"]
      Targets["dxrt:: targets<br/>created"]

      Set --> Find --> Proj --> Targets

      style Set fill:#FFE4B5,stroke:#333,color:#000
      style Find fill:#DDA0DD,stroke:#333,color:#000
      style Proj fill:#DDA0DD,stroke:#333,color:#000
      style Targets fill:#90EE90,stroke:#333,color:#000

Why the Inputs Freeze
---------------------

The first call resolves the target once into a registry that stays fixed for
the configure run. Resolution produces a connected set of values, so changing
one input afterwards would leave the others inconsistent; a later change to the
frozen inputs is therefore an error. The reasoning is the same as for target
resolution, explained in :ref:`frozen-inputs`. Repeated calls, including those
made by the packages and modules the framework loads, are no-ops, so any part
of the build can declare the dependency without coordinating with the others.

Trade-offs
----------

* **Ordering is the application's job.** The framework can only select a
  toolchain before ``project()``; a late first call is accepted only in the
  cases listed in :doc:`../reference/cmake-integration`, and otherwise
  configuration fails with a diagnostic.
* **Defaults, not overrides.** Activation sets ``BOARD``, the Zephyr module
  roots and the toolchain only where the application has not. This keeps
  existing applications in control, at the cost that a value set early by
  mistake is not corrected. The framework does check the toolchain file and
  its required inputs; see :ref:`toolchains-precedence` and
  :ref:`toolchains-inputs`.
* **Fixed inputs, no mid-configure changes.** Freezing keeps derived values
  consistent, but an application cannot retarget a configure run.
* **Convention-based toolchains.** A toolchain variant is selected only when
  ``cmake/toolchains/<variant>/toolchain.cmake`` exists; otherwise the
  application supplies ``CMAKE_TOOLCHAIN_FILE`` itself. See
  :ref:`toolchains-selection`.

Related
-------

* :doc:`../reference/cmake-integration`: build variables, lifecycle steps
  and target naming.
* :doc:`target-resolution`: why resolution inputs are frozen.
* :doc:`repository-layout`: where modules live in the source tree.
* :doc:`../developer-guide/adding-nodes`: the node-creation procedure.
* :doc:`../reference/testing`: the testing component.
* :doc:`../developer-guide/framework-development`: contributor build steps.
