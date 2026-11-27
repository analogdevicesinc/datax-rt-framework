.. doc-type: landing; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

:orphan:

.. _documentation-developer-guide:

Developer Guides
================

.. description::

   Guides for changing the framework, adding packages and targets, and
   contributing documentation.

These guides are for contributors, and for integrators who extend the
framework with packages and targets. They are how-to content for people who
extend the framework; the guides for people who use it are the
:ref:`User Guides <how-to>`. Runtime concepts are in
:ref:`documentation-architecture`.

Not here: lookup material for contributors, such as the :doc:`test
infrastructure <../reference/testing>`, :doc:`CI
<../reference/ci-infrastructure>`, and :ref:`documentation standards
<reference-documentation-standards>`, is in the :ref:`reference-section`.

Targets and Toolchains
----------------------

Add a SoC target to the framework or to a package (:ref:`how-to-targets`).

* :ref:`framework-add-target`: add a SoC target to the framework tree.
* :ref:`verify-soc-target`: confirm that the target resolves.
* :ref:`add-a-toolchain-variant`: add a toolchain variant to the framework
  when none fits the SoC.
* :ref:`manage-module-compatibility`: exclude or restrict modules for a
  family, SoC, or subsystem, and find out why a module is skipped.

Packages and Modules
--------------------

Extend the framework from a package (:ref:`package-developer-guide`).

* :ref:`package-create`: create a package that provides a node module.
* :ref:`package-add-example`: add an example application that uses the
  package.
* :ref:`package-test`: build and run the framework tests against your package.
* :ref:`add-a-module`: add a node module.

Contributing
------------

Change the framework itself and contribute documentation
(:doc:`contributing`).

* :doc:`framework-development`: set up a contributor checkout, build the
  framework, and find where to go next.
* :ref:`cim-use-own-framework-checkout`: build local framework changes using
  workspace-managed dependencies.
* :doc:`adding-nodes`: implement a header-only template node.
* :doc:`run-framework-tests`: run host and CMake behavior tests.
* :doc:`documentation`: build and preview documentation.
* :doc:`writing-documentation`: write a page.
* :doc:`reviewing-documentation`: review a documentation change.
