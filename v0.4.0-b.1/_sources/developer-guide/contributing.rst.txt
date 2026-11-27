.. doc-type: landing; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _developer-guide-framework:

Contribute to the Framework
===========================

.. description::

   Set up a framework checkout, add a node, and run the framework tests. Build,
   write, and review documentation.

For contributors. Change the framework itself: set up a checkout, add a node,
and run the framework tests. For how the framework is built, see
:doc:`../explanation/build-system`.

* :doc:`framework-development`: set up a contributor checkout, build the
  framework, and find where to go next.
* :ref:`cim-use-own-framework-checkout`: build local framework changes using
  workspace-managed dependencies.
* :doc:`adding-nodes`: implement a header-only template node.
* :doc:`run-framework-tests`: run host and CMake behavior tests.

.. _developer-guide-documentation:

Contribute Documentation
------------------------

For contributors. Build, write, and review the documentation. Standards and
templates are in :ref:`reference-documentation-standards`.

* :doc:`documentation`: build and preview documentation.
* :doc:`writing-documentation`: write a page.
* :doc:`reviewing-documentation`: review a documentation change.

For background, :doc:`../explanation/documentation-model` explains the
reasoning behind the page structure.

.. toctree::
   :maxdepth: 1
   :hidden:

   framework-development
   use-own-framework-checkout
   adding-nodes
   run-framework-tests
   documentation
   writing-documentation
   reviewing-documentation
