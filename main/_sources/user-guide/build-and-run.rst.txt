.. doc-type: landing; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-build-and-run:

Build and Run Applications
==========================

.. description::

   Generate an application from YAML with the Codegen CLI and bring in your
   own algorithm.

For application developers and integrators. Generate an application from YAML
with the :term:`Codegen CLI` (``datax-rt``) and bring in your own algorithm.

* :doc:`cli-guide`: build and generate a signal-chain application from YAML.
* :doc:`external-algorithm`: integrate a Simulink-generated or hand-written
  algorithm with ``ExternalNode``.
* :doc:`build-an-example-outside-the-framework`: copy an example to your own
  directory and build it against the framework.

.. toctree::
   :maxdepth: 1
   :hidden:

   cli-guide
   external-algorithm
   build-an-example-outside-the-framework
