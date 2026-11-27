.. doc-type: reference; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-discovery:

Package Discovery
=================

.. description::

   Sources, precedence, registry files, and selection rules by which the build
   finds and selects packages, and the places the Codegen CLI reads instead.

This page specifies how the build finds and selects :term:`packages <package>`
and which descriptors the :term:`Codegen CLI` (``datax-rt``) reads, for
application developers and integrators. The variables that feed discovery are
defined in :doc:`../environment-variables`. The files and directories of a
:term:`package root` are in :ref:`package-layout`.

Discovery Sources
-----------------

The build resolver searches these sources in precedence order:

#. Explicit package roots: the CMake variable or cache entry
   ``DATAX_RT_PACKAGE_PATH``. When both are set, the cache entry wins.
#. The :envvar:`DATAX_RT_PACKAGE_PATH` environment variable.
#. The workspace registry file.
#. The user registry file.
#. Installed packages: each directory under ``<framework>/../packages`` and
   under ``<prefix>/share/dataxrt/packages`` for every prefix on
   ``CMAKE_PREFIX_PATH``.
#. Package roots immediately under ``<workspace>/packages``.
#. Package roots immediately under ``<framework>/packages``.

.. note::

   Packages under ``<framework>/packages`` or ``<workspace>/packages`` need no
   path variable. Discovery is not recursive. A higher-priority package shadows
   a lower-priority package with the same ID; conflicting roots within one tier
   are an error.

The markers of a package root and the module entry point are in
:ref:`package-layout`. Docs-only packages also need a manifest to participate
in discovery.

The workspace comes from a CMake variable or cache entry, then
:envvar:`DATAX_RT_FRAMEWORK_WORKSPACE`, then the nearest directory containing
``datax-rt-workspace.yaml``, checking the framework directory and up to five of
its parents. Without any of these, the build runs without a workspace.

Registry Files
--------------

Registry files list package roots in JSON. Their locations are set by
:envvar:`DATAX_RT_WORKSPACE_PACKAGE_REGISTRY` and
:envvar:`DATAX_RT_PACKAGE_REGISTRY`, whose defaults are in
:doc:`../environment-variables`.

A missing registry file counts as empty. Registries are not read for the
documentation build.

Each registry entry has a ``name`` and a ``root``. The root must be a package
root, as for ``DATAX_RT_PACKAGE_PATH``, and the ``name`` must be the name of
the package found there, which is the manifest ``name`` or else the directory
name.

.. _package-discovery-registry-entries:

Registry Entries
****************

Discovery checks each entry against the package it finds and stops the build
with one of these messages. Each message names the entry and the registry,
as the literal text ``workspace registry`` or ``user registry`` in place of
``<registry>``.

.. list-table::
   :header-rows: 1
   :widths: 55 45

   * - Message
     - Cause
   * - ``Package '<name>' from <registry> has a missing checkout: <root>``
     - ``root`` is not a directory.
   * - ``Package '<name>' from <registry> is not a package root: <root> has no
       dxrt-package.yaml, targets/ or modules/CMakeLists.txt.``
     - ``root`` is not a package root, for example a directory that contains
       packages.
   * - ``Package '<name>' from <registry> is registered at <root>, which
       provides package '<other>'. Fix the entry name or the checkout.``
     - ``name`` differs from the name of the package at ``root``, which is the
       manifest ``name`` or else the directory name.

Package Selection
-----------------

Discovery produces candidates. The build selects from them:

* With ``DXRT_REQUIRED_PACKAGE_IDS`` set, the listed packages are selected.
  An unknown ID is an error.
* With ``DXRT_REQUIRED_PACKAGE_IDS`` defined but empty, only the package that
  provides the target is selected, plus its dependencies.
* With ``DXRT_REQUIRED_PACKAGE_IDS`` unset, every discovered package is
  selected except those under ``<framework>/packages`` and those found only
  under ``<workspace>/packages``. Explicit, environment, registry, and
  installed packages are therefore selected by default.
* The package that owns the target SoC is always selected, whatever the two
  rules above give.
* The dependencies a selected package declares in ``dependencies.packages``
  are selected with it, transitively.
* If more than one discovered package owns the SoC, selection fails with an
  error.

The reasons for these rules are in :ref:`target-resolution`.

Framework documentation includes local packages automatically; see
:ref:`package-documentation`.

.. _package-discovery-cli:

CLI Discovery
-------------

``datax-rt chain validate``, ``chain generate``, ``component list`` and
``show`` do not use the build's discovery. They read descriptors from these
places only:

* :envvar:`DATAX_RT_FRAMEWORK_ROOT` must be set. With it unset, the Codegen
  CLI finds no framework or package descriptors.
* ``<framework>/lib/modules`` and ``<framework>/lib/target``.
* The ``modules/`` and ``targets/`` directories of each package directly under
  ``<framework>/packages``. These need no variable.
* Each directory listed in :envvar:`DXRT_EXTRA_MODULES` for module
  descriptors, and in :envvar:`DXRT_EXTRA_TARGETS` for target descriptors.

The Codegen CLI does not read :envvar:`DATAX_RT_PACKAGE_PATH`, the registry
files, the workspace, or installed packages. To make a package outside the
framework visible to the Codegen CLI, list its ``modules/`` directory in
:envvar:`DXRT_EXTRA_MODULES` and its ``targets/`` directory in
:envvar:`DXRT_EXTRA_TARGETS`:

.. shell::

   $DXRT_EXTRA_MODULES=/path/to/acme/modules \
    DXRT_EXTRA_TARGETS=/path/to/acme/targets \
    datax-rt chain validate signal_chain.yaml

.. _package-discovery-readers:

Which Tool Reads Which Variable
*******************************

.. list-table::
   :header-rows: 1
   :widths: 30 35 35

   * - Variable
     - Build (CMake)
     - Codegen CLI
   * - :envvar:`DATAX_RT_PACKAGE_PATH`
     - Reads it. Each entry is a package root.
     - Does not read it.
   * - :envvar:`DXRT_EXTRA_MODULES`
     - Reads it. Each entry is a module root with a
       :file:`CMakeLists.txt` at its top. A package root, with the file
       under :file:`modules/`, is logged as ``Module root '<root>' has no
       CMakeLists.txt`` and skipped, and linking its module then fails
       with "target not found".
     - Reads it. Each entry holds node descriptors.
   * - :envvar:`DXRT_EXTRA_TARGETS`
     - Ignores it and warns ``DXRT_EXTRA_TARGETS (...) is no longer
       read``.
     - Reads it. Each entry holds target descriptors.
   * - ``DXRT_REQUIRED_PACKAGE_IDS``
     - Reads it as a CMake variable. For a package in
       :file:`<framework>/packages`, only this variable, the package
       providing the target, or a selected package that depends on it
       selects the package; see `Package Selection`_.
     - Does not read it.

``DXRT_REQUIRED_PACKAGE_IDS`` is a CMake variable and does not reach the
Codegen CLI. The failure messages of ``chain validate`` are in
:ref:`soc-yaml-validation-errors`, and the node id precedence is in
:ref:`package-layout-node-descriptors`.

Related
-------

* :doc:`package-layout`: package root markers, manifest keys and layout.
* :doc:`../environment-variables`: the variables that feed discovery.
* :doc:`../target-descriptors/target-resolution`: how the build resolves the
  target.
* :doc:`../cli-reference`: the Codegen CLI commands that read package
  descriptors.
