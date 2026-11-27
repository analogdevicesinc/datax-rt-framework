.. doc-type: landing; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

:orphan:

.. _how-to:

User Guides
===========

.. description::

   Task guides for application developers and integrators: workspace, Codegen
   CLI, algorithms, logging, and profiling.

Task guides for people who use the framework: application developers and
integrators who set up a workspace, generate and run applications with the
:term:`Codegen CLI` (``datax-rt``), and
diagnose them. Each guide states its prerequisites and the steps to reach an
outcome.

Not here: guided introductions are in the :ref:`Tutorials
<documentation-examples>` (the Examples and Demos page); lookup material is in
the :ref:`reference-section`; the reasons behind the design are in
:ref:`documentation-architecture`. Changing the framework, adding packages or
targets, and contributing documentation are in the
:ref:`documentation-developer-guide`.

Workspace
---------

* :ref:`cim-install`: install or update the workspace provisioning tool.
* :ref:`cim-activate-workspace`: activate, refresh, or customize a shell.
* :ref:`cim-use-external-package`: expose a package's examples and Make
  targets.
* :ref:`cim-troubleshooting`: diagnose and repair workspace failures.

:ref:`cim-workspace` groups these tasks with related reference and explanation
pages.

Applications
------------

* :doc:`cli-guide`: build and generate a signal-chain application from YAML.
* :doc:`external-algorithm`: integrate a Simulink-generated or hand-written
  algorithm with ``ExternalNode``.
* :doc:`build-an-example-outside-the-framework`: copy an example to your own
  directory and build it against the framework.

:doc:`build-and-run` groups these guides.

Runtime
-------

* :doc:`configure-logging`: add logging to a module and set its levels.
* :doc:`profile-an-application`: configure instrumentation and capture
  a trace.
* :doc:`pipeline-shell`: control chains, params, and taps from the Zephyr
  shell.

:doc:`diagnostics` groups these guides.
