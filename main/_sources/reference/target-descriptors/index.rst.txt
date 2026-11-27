.. doc-type: landing; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-target-descriptors:

Target Descriptors
==================

.. description::

   Lookup material for targets: soc.yaml and compatibility.yaml keys, the
   files and flash hooks of a target directory, target resolution, and
   toolchains.

This group lists the files and YAML keys that define framework and package
targets. It is lookup material for contributors and integrators. To add a
target, see :ref:`framework-add-target` or :ref:`package-add-target`; to check
one, see :ref:`verify-soc-target`.

* :ref:`soc-yaml`: the SoC directory and the keys of ``soc.yaml``.
* :ref:`target-directory`: the files that a SoC directory and a board
  directory provide, and the CMake contract of a target.
* :ref:`compatibility-yaml`: the ``compatibility.yaml`` rules that remove
  modules from a family, SoC, or subsystem.
* :ref:`target-resolution-rules`: how :envvar:`DXRT_TARGET` resolves to a SoC
  and its owning package.
* :doc:`toolchains`: the toolchain variants and how the build selects one.

:ref:`about-targets` explains the reasoning behind targets.

.. toctree::
   :hidden:

   SoC YAML Syntax <soc-yaml>
   Target Directory Layout <target-directory>
   Compatibility YAML Syntax <compatibility-yaml>
   Target Resolution Rules <target-resolution>
   Toolchains <toolchains>
