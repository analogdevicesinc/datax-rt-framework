.. doc-type: landing; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-build-and-test:

Standards, Test and CI
======================

.. description::

   Coding conventions, tests, and the documentation CI of the framework, as
   lookup material.

This group is for contributors who need an exact convention or test option.
It does not hold procedures, which are in the
:ref:`Developer Guides <documentation-developer-guide>`.

* :doc:`coding-standards`: the C++ conventions of the framework.
* :doc:`testing`: the test layout, CMake components, and test helpers.
* :doc:`ci-infrastructure`: the documentation CI jobs and their settings.

.. _reference-documentation-standards:

Documentation Standards
-----------------------

This section is for contributors who write or review documentation. It states
the rules that pages follow; the procedures are in
:doc:`../developer-guide/writing-documentation`.

* :doc:`documentation-guidelines`: the rules for page types, style, and
  structure.
* :doc:`documentation-templates`: the skeleton of each page type.
* :doc:`documentation-tooling`: the build commands, roles, and variables.
* :doc:`api-documentation`: how Doxygen comments become API pages.

.. toctree::
   :hidden:
   :maxdepth: 1

   coding-standards
   testing
   ci-infrastructure
   documentation-guidelines
   documentation-templates
   documentation-tooling
   api-documentation
