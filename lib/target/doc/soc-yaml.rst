.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _soc-yaml:

SoC YAML Syntax
===============

This page lists the keys of ``soc.yaml``, the descriptor that defines a SoC
and its subsystems, for integrators who add or change a target in the
framework or in a package. The rules that remove modules from a target are in
`Compatibility YAML Syntax`_.

To add a target, see `Add a Framework Target`_ or `Add a Package Target`_.
`About Targets`_ explains the reasoning, `Glossary`_ defines the terms, and
`Target Resolution`_ describes how ``DXRT_TARGET`` resolves to a SoC and its
package.

.. _soc-yaml-soc-directory:

SoC Directory
-------------

A SoC directory holds one ``soc.yaml``. Its directory name is the SoC
name, the middle segment of ``DXRT_TARGET=<board>/<soc>/<subsystem>``.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Location
     - Layout
   * - Framework
     - ``lib/target/<family>/<soc>/``.
   * - Package
     - Any depth under the package target root (``targets/`` by
       default, see `Package Layout`_), such as ``targets/<soc>/`` or
       ``targets/<family>/<soc>/``.

The resolver searches ``lib/target`` and the target root of every
discovered package for a ``soc.yaml`` whose parent directory is named
``<soc>``:

* No match stops the build with ``No soc directory named '<soc>' found
  under: ...``.
* More than one match stops the build with ``SoC '<soc>' is provided by
  multiple directories: ...``. SoC names are therefore unique across the
  framework and all discovered packages, selected or not.
* A SoC found in a package selects that package for the build.
* A package SoC may sit in a family directory that has the same name as a
  framework family. Only the SoC names must be unique; family directory names
  are not compared across the framework and the packages.

The files of a SoC directory and of a board directory, the family directory,
and which files are required, are described in `Target Directory Layout`_.

.. _soc-yaml-target-identifier:

Target Identifier
-----------------

``DXRT_TARGET`` selects one subsystem of one SoC:

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Form
     - Meaning
   * - ``<board>/<soc>/<subsystem>``
     - Subsystem ``<subsystem>`` of the SoC directory ``<soc>`` on board
       ``<board>``. With more than three segments, the last three are used.
   * - ``host/<arch>``
     - The host SoC ``<arch>`` (``lib/target/host/<arch>/``), subsystem
       ``<arch>``. ``amd64`` and ``x64`` mean ``x86_64``; ``arm64`` means
       ``aarch64``.
   * - ``host``
     - ``host/<arch>`` for the architecture of the build machine.

Any other form is rejected with ``DXRT target must be 'host',
'host/<arch>' or 'board/soc/subsystem', got: '...'``.

File Format
-----------

``soc.yaml`` is read at CMake configure time by a minimal YAML reader. It
accepts block mappings, block sequences, flow sequences (``[a, b]``), and
plain or quoted scalars. It does not support flow mappings (``{a: 1}``),
anchors and aliases, tags, block scalars (``|``, ``>``), or multiple
documents; a key that uses one of them is dropped with a warning.

The build validates the descriptor strictly, but only the ``subsystems``
entry that matches the selected target; other entries are not checked. A
problem stops configure with a message that contains the ``soc.yaml``
path. Messages are listed in `Validation Errors`_.

Top-Level Keys
--------------

.. list-table::
   :header-rows: 1
   :widths: 16 18 10 10 46

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``family``
     - Non-empty string
     - Yes
     - None
     - Family name, exposed as ``DXRT_COMPAT_FAMILY`` and shown when a
       module is skipped. On the ``noos`` platform it is passed to no-OS as
       ``PLATFORM``. Use the name of the family directory, the parent of the
       SoC directory.
   * - ``subsystems``
     - Non-empty mapping
     - Yes
     - None
     - One entry per subsystem; see `Subsystem Keys`_.

The document root must be a mapping. Other top-level keys are ignored by the
build.

Subsystem Keys
--------------

Each key of ``subsystems`` names a subsystem as ``<soc>/<subsystem>`` or
``<subsystem>``. The part after the last ``/`` is matched against the
subsystem segment of ``DXRT_TARGET``; the part before it is not checked. The
first matching entry is used. Each entry is a mapping:

.. list-table::
   :header-rows: 1
   :widths: 12 20 18 10 40

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``arch``
     - Non-empty string
     - Yes
     - None
     - CPU architecture, such as ``arm``, ``aarch64``, ``x86_64``, or
       ``xtensa``. Exposed as ``DXRT_ARCH``.
   * - ``toolchain``
     - Mapping or list
     - For each supported platform
     - None
     - Toolchain per platform; see `Toolchain`_.
   * - ``zephyr``
     - Mapping
     - No
     - None
     - Zephyr board qualifiers; see `Zephyr Board`_.
   * - ``links``
     - List of mappings
     - No
     - ``[]``
     - Link profiles for multi-target signal chains; see `Link Profiles`_.
   * - ``excluded``
     - List of strings
     - No
     - ``[]``
     - Modules removed from this subsystem; see `Excluded Modules`_.
   * - ``link``
     - Mapping
     - No
     - None
     - Accepted by the validator; nothing reads it.

``arch`` is compared with each ``register_module(COMPATIBILITY_ARCH ...)``
list, which skips modules built for other architectures. When ``arch``
differs from the build machine architecture, the target is cross-compiled.

Toolchain
---------

``toolchain`` declares, for each platform the subsystem supports, the
toolchain variant and its inputs. The platform is ``DXRT_PLATFORM``: one of
``zephyr``, ``bm``, ``posix``, or ``noos``. A platform with no entry, or an
entry with an empty variant, is unsupported: configure stops with ``Target
'...' does not support platform '...'``.

``toolchain`` takes one of three forms.

Platform to variant string:

.. code-block:: yaml

   toolchain:
     zephyr: zephyr
     posix: gcc

Platform to mapping:

.. code-block:: yaml

   toolchain:
     bm:
       variant: acme-sdk
       env: [ACME_SDK_ROOT]
     posix:
       variant: gcc
       triplet: aarch64-linux-gnu

List, whose first item is the variant for every platform; the remaining
items are ignored:

.. code-block:: yaml

   toolchain: [gcc]

Entries that are empty (``""`` or ``null``) are dropped.

A platform mapping has these keys:

.. list-table::
   :header-rows: 1
   :widths: 12 20 10 10 48

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``variant``
     - String
     - No
     - ``""``
     - Toolchain variant; exposed as ``DXRT_TOOLCHAIN_VARIANT``.
   * - ``env``
     - List of strings
     - No
     - ``[]``
     - Names of inputs the toolchain requires, such as an SDK path;
       exposed as ``DXRT_TOOLCHAIN_ENV_REQUIRED``.
   * - ``triplet``
     - String
     - No
     - ``""``
     - GNU triplet of the default cross compiler. When ``arch`` differs
       from the build machine, ``DXRT_TOOLCHAIN_PREFIX`` is
       ``<triplet>-``; otherwise it is empty.

Other keys in a platform mapping are ignored. ``DXRT_TOOLCHAIN_VARIANT`` and
``DXRT_TOOLCHAIN_ENV_REQUIRED`` are defaults: a CMake variable or cache entry
set before the framework is loaded overrides them. How the framework selects
the toolchain from the variant, and when it checks the ``env`` inputs, is
described in `Toolchains`_.

Zephyr Board
------------

The Zephyr board of a subsystem with a ``zephyr`` toolchain is the board
segment of ``DXRT_TARGET`` with the qualifiers ``<soc>/<subsystem>``, so
``BOARD`` equals ``DXRT_TARGET``. ``soc.yaml`` does not name the board: each
board declares the subsystems it supports in its ``board.yaml``; see `Target
Directory Layout`_. The board target is exposed as
``DXRT_ZEPHYR_BOARD_TARGET`` (with ``DXRT_ZEPHYR_BOARD`` and
``DXRT_ZEPHYR_BOARD_QUALIFIERS``) and becomes ``BOARD`` unless the
application sets ``BOARD``.

``zephyr`` overrides the qualifiers, for a SoC whose Zephyr boards use other
ones, such as a single-core SoC that Zephyr names without a subsystem. Leave
it out when the qualifiers are ``[<soc>, <subsystem>]``.

.. list-table::
   :header-rows: 1
   :widths: 14 22 10 10 44

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``qualifiers``
     - List of strings without ``/`` or spaces
     - Yes
     - None
     - Board qualifiers, such as ``[<soc>]``.

Other keys are rejected, ``board`` included. Code generation looks up the
board files by the target name, so it only finds them for the default
qualifiers; see `Target Directory Layout`_.

Link Profiles
-------------

``links`` lists the link profiles that a subsystem offers for connecting to
the other targets of a multi-target signal chain. ``datax-rt chain generate``
reads the list of every target of the chain, and a chain uses a profile as
described in `Link Profile Auto-Selection`_. A single-target chain needs no
profile.

.. list-table::
   :header-rows: 1
   :widths: 12 16 12 10 50

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``id``
     - String
     - Yes
     - None
     - Profile name. Two targets can be linked by profiles with the same
       ``id``, and a chain pins one with ``use``.
   * - ``link``
     - String
     - Yes
     - None
     - Id of a link descriptor, the component YAML with ``type: link``;
       see `Link Descriptor Syntax`_.
   * - ``ports``
     - Mapping
     - No
     - ``{}``
     - Port slot name to port slot profile. The slots are the ones the link
       descriptor declares.
   * - ``settings``
     - Mapping
     - No
     - ``{}``
     - Link settings of this profile, which override the descriptor defaults.

Keys of a port slot profile:

.. list-table::
   :header-rows: 1
   :widths: 12 14 20 10 44

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``transport``
     - String
     - One of ``transport`` or ``port``
     - None
     - Transport the slot uses, such as ``uart`` or ``tcp``. The unique port
       descriptor that supports it on the platform of the target is used.
   * - ``port``
     - String
     - One of ``transport`` or ``port``
     - None
     - Id of the port descriptor to use. It takes precedence over
       ``transport``.
   * - ``settings``
     - Mapping
     - No
     - ``{}``
     - Port settings of this slot.

Other keys in a profile or in a port slot profile are rejected. Link
descriptors come from the framework and from every discovered package. If two
descriptors have the same id, the first one found is kept and a warning is
logged.

The generator looks a profile list up by the full key of the entry in
``subsystems``: ``<soc>/<subsystem>``, or ``<subsystem>`` for a host target.
The matching on the part after the last ``/`` that `Subsystem Keys`_
describes does not apply. The layering of ``settings`` and the selection of a
profile are in `Link Profile Auto-Selection`_.

Excluded Modules
----------------

``excluded`` lists modules that are not built for this subsystem. Entries are
module ids; the format is in `Module Ids`_. The list is added to the
exclusions from ``compatibility.yaml``; see `Compatibility YAML Syntax`_.

Complete Example
----------------

``targets/acme100/soc.yaml`` in a package ``acme`` defines the SoC
``acme100`` with a Zephyr subsystem on the board ``acme_evk``
(``DXRT_TARGET=acme_evk/acme100/m0``) and a Linux subsystem
(``DXRT_TARGET=acme_evk/acme100/a53``). The board directory ``acme_evk/``
holds a ``board.yaml`` with ``subsystems: [m0, a53]``:

.. code-block:: yaml

   # Top-Level Keys
   family: acme

   subsystems:
     acme100/m0:
       # Subsystem Keys
       arch: arm
       # Toolchain
       toolchain:
         zephyr: zephyr
         bm:
           variant: acme-sdk
           env: [ACME_SDK_ROOT]
       # Link Profiles
       links:
         - id: uart
           link: stream
           ports:
             io:
               transport: uart
               settings:
                 baud: [115200, 921600]
       # Excluded Modules
       excluded:
         - biquad
     acme100/a53:
       arch: aarch64
       toolchain:
         posix:
           variant: gcc
           triplet: aarch64-linux-gnu

The framework enforces ``env`` only for a toolchain file of its own; see
`Toolchains`_. The framework has no ``acme-sdk`` toolchain file, so a ``bm``
build of ``acme100/m0`` needs ``CMAKE_TOOLCHAIN_FILE``.

.. _soc-yaml-validation-errors:

Validation Errors
-----------------

Each message starts with the ``soc.yaml`` path, which the table omits,
except the one that starts with ``Target``. A message from a cmake
configure comes after the prefix ``[DXRT] Build configuration resolution
failed for '<target>' / '<platform>'``.

.. list-table::
   :header-rows: 1
   :widths: 55 45

   * - Message
     - Cause
   * - ``document root must be a mapping``
     - The file is not a YAML mapping.
   * - ``'family' is required and must be a non-empty string``
     - ``family`` is missing, empty, or not a string.
   * - ``'subsystems' is required and must be a non-empty mapping``
     - ``subsystems`` is missing, empty, or not a mapping.
   * - ``no subsystem matching '<sub>' found in 'subsystems'``
     - No key matches the subsystem segment of ``DXRT_TARGET``.
   * - ``subsystem '<key>' must be a mapping``
     - The subsystem entry is not a mapping.
   * - ``subsystem '<key>' is missing a non-empty string 'arch'``
     - ``arch`` is missing, empty, or not a string.
   * - ``'toolchain' must be a mapping of platform to toolchain or a list``
     - ``toolchain`` has another shape.
   * - ``'toolchain' list must hold strings``
     - The list form holds a non-string item.
   * - ``toolchain for '<platform>' must be a string or a mapping``
     - A platform entry has another shape.
   * - ``'variant' must be a string``, ``'env' must be a list of strings``,
       ``'triplet' must be a string``
     - A platform mapping key has the wrong type.
   * - ``'boards' is not supported; declare each board in its own
       '<soc_dir>/<board>/board.yaml'``
     - ``soc.yaml`` has a ``boards`` section; see `Target Directory Layout`_.
   * - ``'zephyr.board' is not supported; the Zephyr board is the target's
       board segment. ...``
     - ``zephyr`` names a board. Declare the board in its ``board.yaml`` and
       delete ``zephyr.board``, or the whole ``zephyr`` mapping when the
       qualifiers are ``[<soc>, <subsystem>]``.
   * - ``'zephyr' must be a mapping with 'qualifiers'``
     - ``zephyr`` is not a mapping.
   * - ``unknown 'zephyr' key '<key>'; expected 'qualifiers'``
     - ``zephyr`` has another key.
   * - ``'zephyr.qualifiers' must be a list of names without '/' or
       spaces``
     - ``qualifiers`` is missing or not a list of names.
   * - ``'zephyr' is set but the subsystem has no 'zephyr' toolchain``
     - ``zephyr`` is set on a subsystem that does not build for Zephyr.
   * - ``Target '<target>' does not support platform '<platform>'.``
     - ``toolchain`` has no entry, or an entry with an empty variant, for the
       platform; see `Toolchain`_. CMake reports it before ``project()``.
   * - ``'link' must be a mapping with string 'class-name' and 'header'``
     - The unused ``link`` key is not such a mapping.

``datax-rt chain generate`` reads the ``links`` of every ``soc.yaml`` under
the framework and package target roots, selected or not. A problem in a
``links`` list is reported with these messages:

.. list-table::
   :header-rows: 1
   :widths: 55 45

   * - Message
     - Cause
   * - ``<path>: ...`` with ``Field required`` for
       ``subsystems.<key>.links.<n>.id`` or ``.link``
     - A profile has no ``id`` or no ``link``.
   * - ``<path>: ...`` with ``Extra inputs are not permitted`` for
       ``subsystems.<key>.links.<n>.<key>``
     - A profile or a port slot profile has an unknown key.
   * - ``SoC profile '<id>' for target '<target>' references unknown link
       descriptor '<link>'``
     - No link descriptor with that id is registered.
   * - ``SoC profile '<id>' for target '<target>' references unknown slot(s)
       [...] (link '<link>' declares: [...])``
     - ``ports`` names a slot that the link descriptor does not declare.
   * - ``Slot '<slot>' in profile '<id>' for target '<target>' has no
       transport or pinned port``
     - A slot of the link descriptor has no ``transport`` or ``port`` in the
       profile.

The last three messages cover the targets of the chain only. The messages for
the selection of a profile are in `Link Profile Auto-Selection`_.

``datax-rt chain validate`` reports a SoC that two directories provide as
``[target <id>] <message>``. It skips, without a message, a target whose SoC
it cannot find or read, so the build is the check for the descriptors above.
The CLI scans ``<framework>/packages/*/targets``; package SoCs outside
``<framework>/packages`` need ``DXRT_EXTRA_TARGETS``. See
:ref:`package-discovery-cli`.

Related
-------

* `Target Directory Layout`_: the files of a SoC directory and a board
  directory.
* `Compatibility YAML Syntax`_: the rules that remove modules from a target.
* `Target Resolution`_: how ``DXRT_TARGET`` resolves to a SoC.
* `About Targets`_: the reasoning behind the target model.

.. source-link-targets

.. _Compatibility YAML Syntax: compatibility-yaml.rst
.. _Module Ids: compatibility-yaml.rst#module-ids
.. _Package Layout:
   ../../../doc/reference/package-descriptors/package-layout.rst
.. _Target Directory Layout: target-directory.rst
.. _Add a Framework Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _Add a Package Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _About Targets: ../../../doc/explanation/targets.rst
.. _Glossary: ../../../doc/reference/glossary.rst
.. _Toolchains: ../../../cmake/toolchains/README.rst#toolchain-selection
.. _Target Resolution: ../../../doc/reference/target-descriptors/target-resolution.rst
.. _Link Profile Auto-Selection:
   ../../../doc/reference/signal-chain-yaml-syntax.md#link-profile-auto-selection
.. _Link Descriptor Syntax:
   ../../../doc/reference/component-yaml-syntax.md#link
