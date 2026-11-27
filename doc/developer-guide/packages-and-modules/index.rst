.. doc-type: landing; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-developer-guide:

Packages and Modules
====================

.. description::

   Create a package, add an example to it and test it, or add a node module
   to the framework, to a package, or to a standalone folder.

These guides show integrators how to extend DataX-RT from outside the
framework tree with a package: a directory that adds modules, targets,
examples, tests, and documentation. A package needs no registration. The
build and the Codegen CLI find it by different rules; see
:ref:`package-discovery`.

.. _extend-the-framework:

Choose how to extend the framework
----------------------------------

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - You want
     - Go to
   * - A node used by one example only
     - :doc:`/examples/custom-node`. For a node that wraps an external
       algorithm locally, see :doc:`/examples/conv1d-node`.
   * - A reusable node outside the framework
     - :ref:`add-a-module`; for a single
       node, see :ref:`package-single-node`
   * - An external algorithm as a node (Simulink is the reference case)
     - :ref:`external-algorithm-reuse-as-node`
   * - A new target or SoC
     - :ref:`framework-add-target` (group: :ref:`how-to-targets`)
   * - A full package with nodes, targets, and examples
     - :ref:`package-create`

.. _how-to-modules:

Add a Module
------------

:ref:`add-a-module` covers all routes. Tabs in the page pick the route.

Not Here
--------

* How to write the node itself: :doc:`/developer-guide/adding-nodes`.

Reading Order
-------------

#. :ref:`package-create`: create a package that provides a node module.
#. To add a target to your package, see :ref:`package-add-target` (the
   Package tab).
#. :ref:`package-add-example`: add an example application that uses the
   package.
#. :ref:`package-test`: build and run the framework tests against your
   package.

For package layout and target descriptor lookup, see
:ref:`reference-package-descriptors` and
:ref:`reference-target-descriptors`. To build the package documentation, see
:ref:`package-documentation`.

.. toctree::
   :hidden:

   Create a Package <create-a-package>
   Add an Example to a Package <add-an-example-to-a-package>
   Test a Package <test-a-package>
   Add a Module <add-a-module>
