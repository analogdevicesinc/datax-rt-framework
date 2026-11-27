.. doc-type: landing; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-cli-and-formats:

CLI and YAML Formats
====================

.. description::

   The Codegen CLI commands and the YAML formats of signal chains and
   components, as lookup material.

This section is for application developers who write signal chains and
components and run the :term:`Codegen CLI` (``datax-rt``). It does not hold
task walkthroughs, which are in :ref:`how-to`.

* :doc:`cli-reference`: the commands, arguments, options, and exit status.
* :doc:`signal-chain-yaml-syntax`: the keys of a signal chain file.
* :doc:`component-yaml-syntax`: the keys of a component descriptor.
* :doc:`environment-variables`: the variables that select targets, platforms,
  and packages.
* :doc:`cmake-integration`: the build variables, configure lifecycle, and
  module target names an application uses.

.. toctree::
   :hidden:
   :maxdepth: 1

   cli-reference
   signal-chain-yaml-syntax
   component-yaml-syntax
   environment-variables
   cmake-integration
