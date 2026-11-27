.. doc-type: landing; audience: integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-package-descriptors:

Package Descriptors
===================

.. description::

   Lookup pages for integrators who write a package: layout, manifest keys,
   module registration, and package discovery.

This group holds lookup material for integrators who write a package: package
root markers, layout, the ``dxrt-package.yaml`` manifest, and how the build
finds and selects packages. It does not walk you through package creation; see
:ref:`package-developer-guide`.

* :ref:`package-layout`: package root markers, directories, the manifest,
  and ``register_module()`` keywords.
* :ref:`package-discovery`: discovery sources, precedence, registry files,
  and package selection.

.. toctree::
   :hidden:

   Package Layout <package-layout>
   Package Discovery <package-discovery>
