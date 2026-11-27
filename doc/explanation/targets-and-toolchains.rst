.. doc-type: landing; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _explanation-targets-and-workspace:

Targets and Toolchains
======================

.. description::

   Why targets are described and resolved as they are.

For integrators and contributors. Why targets are described and resolved the
way they are.

* :doc:`targets`: what a target is, and whether a target belongs in the
  framework or in a package.
* :doc:`target-resolution`: how ``DXRT_TARGET`` becomes a SoC directory, an
  owning package, and the build inputs.
* :doc:`compatibility-rules`: compatibility rules let a target say which
  modules it does not build, so one source tree serves all targets.
* :doc:`toolchains`: a target does not ship a compiler. It names the
  toolchain it needs, and the framework configures that toolchain from the
  target.

.. toctree::
   :maxdepth: 1
   :hidden:

   targets
   target-resolution
   compatibility-rules
   toolchains
