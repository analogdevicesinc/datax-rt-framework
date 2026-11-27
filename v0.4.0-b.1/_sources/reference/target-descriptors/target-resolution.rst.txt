.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _target-resolution-rules:

Target Resolution Rules
=======================

.. description::

   How the build and the CLI turn a target identifier into a SoC directory,
   an owning package, and frozen build inputs.

This page specifies the inputs, SoC lookup, package selection, and derived
build state used to resolve a target, for integrators and contributors.
Identifier syntax is in :ref:`soc-yaml-target-identifier`; the rationale is in
:doc:`../../explanation/target-resolution`.

Inputs
------

* CMake reads the target from :envvar:`DXRT_TARGET`.
* ``datax-rt chain validate`` and ``datax-rt chain generate`` read each
  chain's ``target:`` value.
* All tools accept the forms in :ref:`soc-yaml-target-identifier`.
* Package discovery supplies package target roots; its sources and precedence
  are listed in :ref:`package-discovery`.

SoC Directory Lookup
--------------------

The middle target-identifier segment names a SoC directory. The resolver
searches ``lib/target`` and the target roots of every discovered package for
that directory. The directory name, not the ``family`` key in ``soc.yaml``,
is the SoC name. Its parent directory is its family. See
:ref:`soc-yaml-soc-directory` for the directory layout and errors.

Exactly one matching SoC directory must exist:

* No match stops the build because the named SoC cannot be found.
* More than one match is an error. Names are unique across the framework and
  all discovered packages, whether selected or not.
* A match in a package target root selects that owning package.

A malformed target identifier is rejected before the build proceeds. An
unselected package contributes no build targets, but its manifests and
descriptors are loaded; malformed package metadata can therefore still fail
configuration.

Package Selection
-----------------

The owning package is selected with the target, and its dependencies are
selected with it. A package that owns the SoC cannot be omitted from a build
that uses that SoC. A SoC under ``lib/target`` is a framework SoC and has no
owning package. Package discovery and required-package selection are described
in :ref:`package-discovery`.

Derived Build Inputs
--------------------

CMake resolves the target once during configure and records the result in
``generated/dxrt_build_config.json`` in the build directory. CMake derives the
target variables, merged compatibility rules, toolchain settings, Zephyr
board, and selected package roots from that file. The variables and descriptor
keys are listed in :ref:`target-directory` and :ref:`soc-yaml`.

.. _target-resolution-frozen-inputs:

Frozen Inputs
-------------

``DXRT_TARGET``, ``DXRT_PLATFORM``, and ``DXRT_REQUIRED_PACKAGE_IDS`` are
frozen at the first ``find_package(DataxRtFramework)``. Changing one after
that point is an error because resolution and subsequent Zephyr or toolchain
activation have already used the original values.

Build and Chain Tools
---------------------

The chain validate and generate commands search ``lib/target``, the target
roots of the packages under ``<framework>/packages``, and
:envvar:`DXRT_EXTRA_TARGETS`, with the build's SoC lookup. They do not read
:envvar:`DATAX_RT_PACKAGE_PATH`; see :ref:`package-discovery-cli`. A SoC they
find receives the same compatibility check and ``links`` profile discovery.
``chain validate`` skips a target whose SoC it cannot find, so the build is the
check of a target's descriptors.

To add a target, see :ref:`how-to-targets`; the target directory contract is
in :ref:`target-directory`.

Related
-------

* :doc:`../../explanation/target-resolution`: the rationale.
* :doc:`../environment-variables`: the variables that supply the inputs.
* :doc:`index`: the descriptor files and keys.
