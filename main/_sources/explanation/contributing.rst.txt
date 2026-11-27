.. doc-type: landing; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _explanation-platform-and-build:

Code, Build and Documentation
=============================

.. description::

   How the framework's code, build, and documentation are organized.

For integrators and contributors. How the framework's code, build, and
documentation are organized.

* :doc:`atl`: why the framework uses its own ``atl::`` types instead of
  ``std::``.
* :doc:`build-system`: why modules are CMake targets and how the configure
  lifecycle is ordered.
* :doc:`repository-layout`: how the source tree is organized by hardware
  specificity.
* :doc:`template-nodes`: why multi-type nodes are header-only templates.
* :doc:`documentation-model`: why the documentation separates learning, tasks,
  lookup, and design discussion.

.. toctree::
   :maxdepth: 1
   :hidden:

   atl
   build-system
   repository-layout
   template-nodes
   documentation-model
