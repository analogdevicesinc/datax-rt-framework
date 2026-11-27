.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _target-resolution:

Target Resolution
=================

.. description::

   Why a target identifier names a SoC but no package, and what that implies
   for global SoC names, package selection and frozen build inputs.

A :term:`target identifier` names a place to run, but does not name a
:term:`package`. The
resolver must therefore find the matching SoC directory across framework and
package targets, then make the owning package available to the build. This page
explains the design consequences of that choice. The accepted identifier
forms are in :ref:`soc-yaml-target-identifier`; the lookup and build-input
rules are listed in :doc:`../reference/target-descriptors/target-resolution`.

One Name, One Owner
-------------------

The SoC segment is the only part of the target identifier that can select a
SoC directory. Searching all framework and discovered-package target roots
makes package targets usable without putting a package name into the
identifier. It also means SoC names must be globally unique: if two directories
claim the same name, the identifier cannot tell which one was intended.

Global names are a deliberate trade-off. Package-qualified identifiers could
allow the same SoC name in separate packages, but would make identifiers
longer and introduce another lookup rule. The current model favors one
unambiguous answer shared by build and chain tools.

Resolution and Package Selection
--------------------------------

Finding a package-owned SoC also makes that package part of the build. The
owner's dependencies are needed with it; this follows from the target naming
only the SoC, not a package selection. Framework SoCs have no owning package.
The exact candidate sources, package-selection rules, and error cases are in
:doc:`../reference/target-descriptors/target-resolution` and
:ref:`package-discovery`.

.. _frozen-inputs:

Frozen Inputs
-------------

Resolution produces a connected set of build inputs: target descriptors,
package roots, compatibility rules, and platform-specific settings. Changing
an input after resolution would leave those derived values inconsistent, so
the build treats the resolution inputs as fixed for that configure. The exact
variables and point at which they are frozen are specified in
:doc:`../reference/target-descriptors/target-resolution` and
:ref:`environment-variables`.

The same resolution rules are used by CMake and the chain tools so a target
does not identify different hardware depending on which tool processes it.
The exact shared checks and any distinctions are listed in the reference.

To add a target, see :ref:`how-to-targets`; for a first target, see
:ref:`tutorial-first-target`.

Related
-------

* :doc:`targets`: what a target is and where it belongs.
* :doc:`../reference/target-descriptors/target-resolution`:
  exact lookup, package selection and build-input rules.
* :ref:`package-discovery`: where packages are found.
* :doc:`build-system`: why the build configures before ``project()``.
* :ref:`soc-yaml-target-identifier`: the accepted identifier forms.
