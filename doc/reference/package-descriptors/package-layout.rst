.. doc-type: reference; audience: integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-layout:

Package Layout
==============

.. description::

   Files and directories of a package, the keys of its dxrt-package.yaml
   manifest, and the register_module() keywords its modules use.

This page lists the files and directories of a DataX-RT :term:`package`, the
keys of its ``dxrt-package.yaml`` manifest, and the ``register_module()``
keywords its modules use, for integrators who write a package. How the build
finds and selects packages, including :envvar:`DATAX_RT_PACKAGE_PATH` and
``DXRT_REQUIRED_PACKAGE_IDS``, is in :ref:`package-discovery`. The target
descriptors are in :ref:`soc-yaml` and :ref:`compatibility-yaml`.

The examples use a package ``acme`` that provides the SoC ``acme100``.

Package Root
------------

A directory is a package root when it contains at least one of:

* ``dxrt-package.yaml``; it only has to exist.
* a ``targets/`` directory.
* a ``modules/CMakeLists.txt`` file.

The test always uses the names ``targets/`` and ``modules/``. A package that
moves them with ``layout`` (see `Layout Keys`_) needs a manifest to be found.
A root ``CMakeLists.txt`` does not mark a package, and the build does not
read it. Root-level modules require an explicit manifest
``layout.modules: .``.

Each package path names one package root, not a directory of packages. A
path that is not a package root stops the build. This holds for the roots
in ``DATAX_RT_PACKAGE_PATH``, for explicit roots, and for the ``root`` of
every registry entry (see :ref:`package-discovery-registry-entries`).

Directory Layout
----------------

.. code-block:: text

   acme/                     package root; the directory name is the
                             include prefix
     dxrt-package.yaml       optional manifest
     modules/
       CMakeLists.txt        module entry point: register_module() calls
       scale_node.yaml       component descriptor
       scale_node.hpp
       scale_node.cpp
     targets/
       acme100/              SoC directory: soc.yaml, compatibility.yaml,
                             CMakeLists.txt, board directories
     zephyr/
       module.yml            optional Zephyr module
     doc/                    optional package documentation
     README.md               optional package entry point

Layout Keys
-----------

The manifest ``layout`` mapping moves a directory or file. Each value is a
non-empty path relative to the package root that must resolve beneath it
(``.`` is allowed). An unknown key is an error.

Write :file:`dxrt-package.yaml` in block style, as in
``layout:`` followed by an indented ``targets: .``. The build's YAML reader
skips inline (flow) mappings and logs ``flow mapping is unsupported; value
skipped``.

.. list-table::
   :header-rows: 1
   :widths: 16 10 10 24 40

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``targets``
     - Path
     - No
     - ``targets``
     - Present when it is a directory. Used for SoC search, the selected
       SoC's ``CMakeLists.txt``, derived ``provides.targets``, the package API
       reference.
   * - ``modules``
     - Path
     - No
     - ``modules``
     - Present when it contains ``CMakeLists.txt``. Added with
       ``add_subdirectory()`` when the package is selected; component catalog
       and API reference of the package docs.
   * - ``docs``
     - Path
     - No
     - ``doc``
     - Present when it is a directory. Used for package documentation.
   * - ``examples``
     - Path
     - No
     - ``examples``
     - Present when it is a directory. Recorded only by CMake. Workspace Make
       integration reads ``examples/*/cim.mk`` and requires this default; see
       :ref:`package-layout-examples-make`.
   * - ``tests``
     - Path
     - No
     - ``tests``
     - Present when it contains ``CMakeLists.txt``. Recorded only.
   * - ``cmake-presets``
     - Path
     - No
     - ``CMakePresets.json``
     - Present when it is a file. Recorded only.

"Recorded only" keys are validated and stored in the build configuration,
but nothing in CMake uses them.

.. _package-layout-examples-make:

Examples and Workspace Make
***************************

The workspace ``Makefile`` includes ``<package>/examples/*/cim.mk`` for each
package root in ``DATAX_RT_PACKAGE_PATH``. It does not read
``layout.examples``, so workspace Make integration requires the examples to
be in ``examples/``. The examples of a package that sets ``layout.examples``
to any other directory do not join workspace Make.

.. _package-layout-include-prefix:

Package Id and Include Prefix
-----------------------------

The package id is the manifest ``name``, or the package directory name when
``name`` is absent. The id names the package in
``DXRT_REQUIRED_PACKAGE_IDS``, in ``dependencies.packages``, and in the
documentation build.

For a selected package outside ``<framework>/packages``, the build adds the
parent of the package root to the include path of every module. Headers are
therefore included as ``<package-directory>/<path-from-root>``, using the
directory name, not the id:

.. code-block:: cpp

   #include "acme/modules/scale_node.hpp"

A package under ``<framework>/packages`` gets no include root and adds its
own with ``INCLUDE_DIRS``.

Keep the directory name, the id, and the ``register_module()`` ``NAMESPACE``
equal. ``NAMESPACE`` must be lowercase letters, digits, and underscores,
starting with a letter, so choose an id of that form.

Manifest Keys
-------------

These are the keys of ``dxrt-package.yaml``.

The manifest is optional; without it every default applies. Its root must be
a mapping. It is read by the same minimal YAML reader as ``soc.yaml``, which
does not support flow mappings, anchors, or block scalars.

.. list-table::
   :header-rows: 1
   :widths: 24 16 10 16 34

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``name``
     - Non-blank string
     - No
     - Directory name
     - Package id.
   * - ``version``
     - Non-blank string
     - No
     - None
     - Package version. Quote numeric values (``"1.10"``). Recorded only; no
       version check uses it.
   * - ``title``
     - String
     - No
     - Package id
     - Title of the package documentation.
   * - ``description``
     - String
     - No
     - None
     - Text of the generated documentation landing page.
   * - ``layout``
     - Mapping
     - No
     - Defaults above
     - Directory overrides; see `Layout Keys`_.
   * - ``dependencies.packages``
     - List of unique package ids
     - No
     - ``[]``
     - Packages selected together with this one.
   * - ``provides.nodes``, ``provides.targets``,
       ``provides.capabilities``
     - Lists of non-empty strings
     - No
     - Derived
     - Recorded only. A non-empty list replaces the value derived from the
       descriptors.

Other top-level keys are kept but not interpreted. ``dependencies`` and
``provides`` reject unknown subkeys.

When the build selects a package, it also selects every package in its
``dependencies.packages`` closure. A dependency that is not discovered stops
the build with ``Package '<package>' requires undiscovered package
'<dependency>'.``; a cycle stops it with ``Package dependency cycle: ...``.

CMake configures again when the ``soc.yaml`` or ``compatibility.yaml`` of the
target changes. A change to a package manifest, a registry file, or the
workspace marker ``datax-rt-workspace.yaml`` is not noticed; re-run configure
then.

Example:

.. code-block:: yaml
   :caption: acme/dxrt-package.yaml

   name: acme
   version: "1.0.0"
   title: ACME Package
   description: Nodes and targets for the ACME100 SoC.
   dependencies:
     packages: [acme_common]

Module Registration
-------------------

``modules/CMakeLists.txt`` calls ``find_package(DataxRtFramework <version>
CONFIG REQUIRED)`` and then ``register_module()`` once per module:

.. code-block:: cmake

   find_package(DataxRtFramework 0.4 CONFIG REQUIRED)

   register_module(
       NAMESPACE acme
       NAME scale
       SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.cpp
       HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.hpp
   )

``register_module()`` creates the INTERFACE library
``<namespace>_<name>_module`` with the alias ``<namespace>::<name>``, linked
to the framework core. ``compatibility.yaml`` refers to the module by its id;
see :ref:`compatibility-module-ids`.

.. list-table::
   :header-rows: 1
   :widths: 24 10 10 12 44

   * - Keyword
     - Type
     - Required
     - Default
     - Description
   * - ``NAME``
     - String
     - Yes
     - None
     - Module name. A ``::`` in it stops the build with ``register_module:
       NAME '<name>' must not contain '::'; use NAMESPACE``. Use letters,
       digits, and underscores; ``compatibility.yaml`` accepts no other
       characters in a module id.
   * - ``NAMESPACE``
     - String
     - No
     - ``dxrt``
     - Namespace. Must match ``^[a-z][a-z0-9_]*$``.
   * - ``SOURCES``
     - List
     - No
     - Empty
     - Source files.
   * - ``HEADERS``
     - List
     - No
     - Empty
     - Public headers, added to the ``public_headers`` file set.
   * - ``INCLUDE_DIRS``
     - List
     - No
     - Empty
     - Extra include directories.
   * - ``DEPENDENCIES``
     - List
     - No
     - Empty
     - CMake packages the module needs. At the end of configure, for each
       module that a built target links, each package is found with
       ``find_package()`` and the module links ``<package>``. A missing
       package stops the build.
   * - ``MODULE_DEPENDENCIES``
     - List
     - No
     - Empty
     - Other modules, by id; a bare name means ``dxrt::<name>``. Each must be
       registered first. If one was skipped, this module is skipped too.
   * - ``REQUIRES_PLATFORM``
     - List
     - No
     - Empty
     - Platforms the module supports. When set, the module is skipped on any
       other ``DXRT_PLATFORM``.
   * - ``COMPATIBILITY_ARCH``
     - List
     - No
     - Empty
     - Architectures the module supports. When set, the module is skipped on
       a target whose ``soc.yaml`` ``arch`` is not listed.
   * - ``ZEPHYR_<KIND>``, ``BM_<KIND>``, ``NOOS_<KIND>``, ``POSIX_<KIND>``
     - List
     - No
     - Empty
     - Per-platform variants, where ``<KIND>`` is ``SOURCES``, ``HEADERS``,
       ``DEPENDENCIES``, or ``INCLUDE_DIRS``.

On the current platform, when ``<PLATFORM>_SOURCES`` or
``<PLATFORM>_HEADERS`` is set, the platform lists replace ``SOURCES`` and
``HEADERS``, and ``<PLATFORM>_DEPENDENCIES`` and ``<PLATFORM>_INCLUDE_DIRS``
fall back to the generic lists when empty. A module with no sources or
headers for the platform, and no ``MODULE_DEPENDENCIES``, is skipped.

A module is also skipped when ``compatibility.yaml`` excludes or restricts
it; see :ref:`about-targets-compatibility` and :ref:`compatibility-yaml`.

.. _package-layout-node-descriptors:

Node Descriptors
----------------

Each node module has a descriptor YAML file next to its sources. The CLI
loads descriptors from these places, in this order of precedence: explicit
paths, ``<framework>/lib/modules``, the ``modules/`` directory of each
package under ``<framework>/packages``, ``<framework>/lib/target``, the
``targets/`` directory of each package under ``<framework>/packages``, then
each directory of ``DXRT_EXTRA_MODULES``; see
:ref:`package-discovery-cli`. When two files
register the same node id, the first registration wins and a warning names
both files, so a package cannot replace a framework node.

.. _package-layout-zephyr-module:

Zephyr Module
-------------

A selected package that has ``zephyr/module.yml`` is a Zephyr module. With
Zephyr auto-selection on (``DXRT_ZEPHYR_AUTO_SELECT``, the default) and
Zephyr not yet loaded, the framework appends the package root to
``ZEPHYR_EXTRA_MODULES`` before loading Zephyr; the package needs no
``ZEPHYR_EXTRA_MODULES`` entry of its own. Otherwise, the application adds
the module, and the framework warns when a selected package's module is
missing from the Zephyr build. Use the module for devicetree bindings
(``build.settings.dts_root``) or Kconfig (``build.kconfig``), following the
Zephyr ``module.yml`` format.

Package Documentation
---------------------

A package is published in the documentation when it has a docs directory
(``layout.docs``, default ``doc/``) or a ``README.md`` or ``README.rst`` at
its root. The manifest ``title`` and ``description`` set the generated
landing page. A documentation-only package has neither ``targets/`` nor
``modules/CMakeLists.txt``, so it needs a manifest to be found. Build steps,
page layout, and label rules are in :ref:`package-documentation`.

Related
-------

* :ref:`package-discovery`: how the build finds and selects packages.
* :ref:`soc-yaml`: the SoC descriptor in a package's ``targets/`` directory.
* :ref:`compatibility-yaml`: the rules that remove modules from a target.
