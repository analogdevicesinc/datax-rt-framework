.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _compatibility-yaml:

Compatibility YAML Syntax
=========================

This page lists the keys of ``compatibility.yaml``, the files that remove
modules from the build of a target family, SoC, or subsystem, for integrators
who add or change a target. The SoC descriptor itself is described in
`SoC YAML Syntax`_.

To add a target, see `Add a Framework Target`_ or `Add a Package Target`_.
`About Targets`_ explains the reasoning, `Glossary`_ defines the terms, and
`Target Resolution`_ describes how the build finds the files.

Files
-----

The rules for a target come from up to three files, read in this order:

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - File
     - Scope
   * - ``<family>/compatibility.yaml``
     - Family file: the directory that contains the SoC directory. A
       package SoC placed directly in ``targets/<soc>/`` uses
       ``targets/compatibility.yaml``.
   * - ``<soc>/compatibility.yaml``
     - SoC file: overrides the family file for this SoC.
   * - ``<soc>/soc.yaml``
     - The ``excluded`` list of the matching subsystem; see `SoC YAML
       Syntax`_.

Both ``compatibility.yaml`` files are optional. The resolver checks module
ids and ignores keys that are not listed below; see `Errors`_.

Keys
----

.. list-table::
   :header-rows: 1
   :widths: 20 20 12 12 8 28

   * - Key
     - Type
     - Files
     - Required
     - Default
     - Description
   * - ``excluded``
     - List of module ids
     - Family, SoC
     - No
     - ``[]``
     - Modules that are not built for any subsystem of the scope.
   * - ``restricted``
     - Mapping of module id to list of subsystems
     - Family, SoC
     - No
     - ``{}``
     - Modules that are built only for the listed subsystems.
   * - ``subsystems.<key>.excluded``
     - List of module ids
     - SoC
     - No
     - ``[]``
     - Modules that are not built for one subsystem. ``<key>`` is
       ``<soc>/<subsystem>`` or ``<subsystem>``, matched as in
       ``soc.yaml``.
   * - ``target``
     - String
     - SoC
     - No
     - None
     - Ignored. Nothing reads it, and a value that differs from the SoC
       directory name is not an error.

In the SoC file, a bare ``excluded:`` (no value) keeps the family list; only
``excluded: []`` clears it. Any other key is ignored, including
``family`` and ``members``, which older files carry.

.. _compatibility-module-ids:

Module Ids
----------

``excluded`` entries and ``restricted`` keys are module ids, the ids that
``register_module()`` gives a module:

* A framework module (namespace ``dxrt``) is written bare: ``gain``.
  The ``dxrt::`` prefix is not accepted.
* A package module is written ``<namespace>::<name>``: ``acme::scale``.

An id must match ``[namespace::]name``, where the namespace is lowercase
letters, digits, and underscores starting with a letter, and the name is
letters, digits, and underscores.

``datax-rt chain validate`` matches a node on its component id and on the
module id of its ``build.cmake-module`` (``dxrt::gain`` is ``gain``). A hyphen
and an underscore count as the same character in a match, so ``gain-ndsp``
matches the rule ``gain_ndsp``.

``restricted`` values are subsystem names: ``<subsystem>`` or
``<soc>/<subsystem>``. A restricted module is built only when the selected
target's subsystem equals one of them, or when ``<soc>/<subsystem>`` of the
target equals one. A full target such as ``acme_evk/acme100/m0`` is not a
subsystem name. Always write subsystem names: the build matches the end of
``DXRT_TARGET`` against the entry (``(^|/)<subsystem>$``), while
``datax-rt chain validate`` compares it exactly, so the two can disagree on
any other form.

Merge Rules
-----------

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Key
     - Result
   * - ``excluded``
     - The family list, replaced as a whole by the SoC list when the SoC
       file has an ``excluded`` key (``excluded: []`` clears it). The SoC
       file's ``subsystems.<key>.excluded`` and the ``soc.yaml``
       ``excluded`` of the matching subsystem are then added.
   * - ``restricted``
     - The family mapping, with each module listed in the SoC file replacing
       the family entry for that module. Modules the SoC file does not list
       keep the family entry.

Errors
------

The build stops with this message when a module id is not valid.
``datax-rt chain validate`` does not report it: it skips the compatibility
check of that target without a message.

.. list-table::
   :header-rows: 1
   :widths: 55 45

   * - Message
     - Cause
   * - ``invalid component name '<name>': use [namespace::]name with
       alphanumeric and underscore only``
     - An ``excluded`` entry or a ``restricted`` key is not a valid module
       id, for example one with the ``dxrt::`` prefix.

Effect on the Build
-------------------

``register_module()`` checks a module in this order and stops at the first
skip. Each skip logs ``[<id>] skipped: <reason>`` and adds an entry to the
``DXRT_COMPAT_SKIPPED`` global property:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Check
     - Log reason
   * - ``COMPATIBILITY_ARCH``, only when ``DXRT_ARCH`` is set
     - ``requires arch [<arch>], target is <arch>``
   * - ``excluded``
     - ``excluded for target <target> (family <family>)``
   * - ``restricted``
     - ``restricted to [<subsystems>], current target is <target>``
   * - ``REQUIRES_PLATFORM``
     - ``requires platform <list>, current target is <platform>``

The ``excluded`` check runs only when the merged list is not empty
(``DXRT_COMPAT_HAS_RULES``). A ``restricted`` rule applies without it. A
module whose ``MODULE_DEPENDENCIES`` names a skipped module is skipped too:
``module dependency <id> unavailable``. An application that links a skipped
module gets the CMake error that the target was not found.
``dxrt_list_modules()`` prints the registered and skipped modules at the end of
module loading. The arguments are in `Package Layout`_.

The merged rules are exposed as ``DXRT_COMPAT_FAMILY``,
``DXRT_COMPAT_EXCLUDED``, ``DXRT_COMPAT_HAS_RULES``,
``DXRT_COMPAT_RESTRICTED``, and ``DXRT_COMPAT_RESTRICTED_<id>``.

``datax-rt chain validate`` checks the ``excluded`` and ``restricted`` rules
for the nodes of a chain, and the ``REQUIRES_PLATFORM`` and
``COMPATIBILITY_ARCH`` of the module of each node. An error reads
``[<chain>/<node>] excluded from family '<family>'``. It does not check
``DXRT_ARCH`` or the dependency rule. It scans
``<framework>/packages/*/targets``; package SoCs elsewhere need
``DXRT_EXTRA_TARGETS``. A target it cannot find is skipped without a message,
so a pass does not prove the target was found. See `Target Resolution`_.

Example
-------

A family ``acme`` with the SoC ``acme100``. The family file builds
``gain`` only on the DSP subsystem and removes a package module from the
whole family:

.. code-block:: yaml

   # targets/acme/compatibility.yaml
   excluded:
     - acme::legacy_io
   restricted:
     gain: [dsp]

The SoC file allows the package module again, widens ``gain`` to the
``m0`` subsystem, and removes ``biquad`` from ``m0`` only:

.. code-block:: yaml

   # targets/acme/acme100/compatibility.yaml
   excluded: []
   restricted:
     gain: [acme100/dsp, acme100/m0]
   subsystems:
     acme100/m0:
       excluded:
         - biquad

For ``DXRT_TARGET=acme_evk/acme100/m0`` the result is: ``excluded`` holds
``biquad``, and ``gain`` is built.

Related
-------

* `SoC YAML Syntax`_: the keys of the SoC descriptor.
* `Target Resolution`_: how the build finds the files.
* `Package Layout`_: the ``register_module()`` arguments.
* `About Targets`_: the reasoning behind the target model.

.. source-link-targets

.. _SoC YAML Syntax: soc-yaml.rst
.. _Target Resolution: ../../../doc/reference/target-descriptors/target-resolution.rst
.. _Add a Framework Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _Add a Package Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _About Targets: ../../../doc/explanation/targets.rst
.. _Package Layout:
   ../../../doc/reference/package-descriptors/package-layout.rst
.. _Glossary: ../../../doc/reference/glossary.rst
