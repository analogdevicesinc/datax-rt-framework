.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _target-directory:

Target Directory Layout
=======================

This page lists the files that the framework reads from a SoC directory and
from a board directory, and what each file must provide. It is for
contributors and integrators who add a target to the framework or to a
package. The keys of ``soc.yaml`` are in `SoC YAML Syntax`_.

To add a target, see `Add a Framework Target`_ or `Add a Package Target`_.
`About Targets`_ explains the reasoning, `Glossary`_ defines the terms, and
`Target Resolution`_ describes how ``DXRT_TARGET`` resolves to these files.

Files in a SoC Directory
------------------------

How the resolver finds a SoC directory is described in `SoC YAML Syntax`_
(`SoC Directory`_). The layout is the same in the framework
(``lib/target/<family>/<soc>/``) and in a package (``<package>/targets/<soc>/``
by default). The parent of the SoC directory is the family directory, and its
``compatibility.yaml`` holds the family rules.

.. code-block:: text

   <family>/
     compatibility.yaml    optional family rules
     <soc>/
       soc.yaml            required SoC and subsystem descriptor
       compatibility.yaml  optional SoC rules
       CMakeLists.txt      optional target sources
       test_support.cmake  optional test wiring
       <board>/            board directory, one per board

.. note::

   A SoC placed directly in a target root, such as ``targets/<soc>/`` of a
   package, has no family directory. The target root takes its place: its
   ``compatibility.yaml`` acts as the family file.

.. list-table::
   :header-rows: 1
   :widths: 30 15 55

   * - File
     - Required
     - Purpose
   * - ``<soc>/soc.yaml``
     - Yes
     - The SoC descriptor; see `SoC YAML Syntax`_.
   * - ``<soc>/compatibility.yaml``
     - No
     - SoC compatibility rules; see `Compatibility YAML Syntax`_.
   * - ``<family>/compatibility.yaml``
     - No
     - Family compatibility rules; see `Compatibility YAML Syntax`_.
   * - ``<soc>/CMakeLists.txt``
     - No
     - Added to the build when this SoC is the selected target. Without it,
       no target sources are built. See `CMake Contract`_.
   * - ``<soc>/<board>/``
     - Yes, per board
     - Board directory, exposed as ``DXRT_BOARD_DIR``. A directory is a
       board only if it holds a ``board.yaml``. Its files are listed in
       `Files in a Board Directory`_.
   * - ``<soc>/test_support.cmake``
     - No
     - Test wiring that the Zephyr test application includes. See `Testing
       Target Support`_.

CMake re-runs configure when ``soc.yaml``, the board's ``board.yaml``, or
either ``compatibility.yaml`` changes. A board ``CMakeLists.txt`` that you add
after the first configure does not trigger a re-configure.

Files in a Board Directory
--------------------------

The board directory is the subdirectory of the SoC directory that is named
like the board segment of ``DXRT_TARGET``. It must hold a ``board.yaml``;
other directories below the SoC directory, such as shared sources, are not
boards. Adding a board for an existing SoC means adding its directory; neither
``soc.yaml`` nor the resolver changes. For ``DXRT_TARGET=acme_evk/acme100/m0``
it can look like this:

.. code-block:: text

   acme100/
     acme_evk/
       board.yaml                   board descriptor
       CMakeLists.txt               board target definitions
       acme_evk_acme100_m0.conf     Zephyr configuration
       acme_evk_acme100_m0.overlay  devicetree overlay
       common.dtsi                  copied with the files above

.. list-table::
   :header-rows: 1
   :widths: 30 15 55

   * - File
     - Required
     - Purpose
   * - ``board.yaml``
     - Yes
     - The subsystems of ``soc.yaml`` that the board supports; see
       `Board Descriptor`_.
   * - ``CMakeLists.txt``
     - No
     - Target definitions for the board, such as the flash hooks. The
       framework adds it after the SoC directory. See `CMake Contract`_ and
       `Flash Hooks`_.
   * - ``<board>_<soc>_<subsystem>.conf``,
       ``<board>_<soc>_<subsystem>.overlay``
     - No
     - Zephyr configuration and devicetree overlay that code generation
       copies for this target, with the ``*.dtsi`` files next to them. See
       `Board Files`_.
   * - Other files
     - No
     - Scripts and sources that the board ``CMakeLists.txt`` uses. The
       framework does not read them.

.. _target-directory-board-descriptor:

Board Descriptor
----------------

``board.yaml`` has one key, ``subsystems``: a non-empty list of the subsystem
names of ``soc.yaml`` that the board supports, each a bare name such as
``m0``, not ``acme100/m0``.

.. code-block:: yaml

   subsystems: [m0]

A target resolves only if its board directory holds a ``board.yaml`` that
lists its subsystem, on every platform and in every target root, including
package and ``DXRT_EXTRA_TARGETS`` directories. Host targets have no board
directory and no ``board.yaml``.

.. list-table::
   :header-rows: 1
   :widths: 55 45

   * - Message
     - Cause
   * - ``Board '<board>' is not declared under <soc_dir>; create
       <soc_dir>/<board>/board.yaml with 'subsystems: [...]'``
     - The board directory exists but has no ``board.yaml``.
   * - ``Board '<board>' is not declared under <soc_dir>; available boards:
       <boards>``
     - There is no board directory of that name; the message lists the
       boards that are declared.
   * - ``Target '<target>': board '<board>' does not support subsystem
       '<sub>'; supported: <subsystems>``
     - ``board.yaml`` does not list the subsystem of ``DXRT_TARGET``.
   * - ``<board.yaml>: subsystem '<sub>' is not declared in <soc.yaml>``
     - ``board.yaml`` lists a subsystem that ``soc.yaml`` does not have.
   * - ``<board.yaml>: unknown key '<key>'; expected 'subsystems'``,
       ``'subsystems' is required and must be a non-empty list``,
       ``subsystem '<sub>' must be a bare name``,
       ``'subsystems' lists a name twice``
     - ``board.yaml`` is malformed.

Resolver Variables
------------------

The resolver sets these CMake variables from the target identifier and the
directory it found:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Variable
     - Value
   * - ``DXRT_BOARD``
     - The board segment of ``DXRT_TARGET``.
   * - ``DXRT_SOC``
     - The SoC segment, the name of the SoC directory.
   * - ``DXRT_TARGET_SUBSYSTEM``
     - The subsystem segment.
   * - ``DXRT_SOC_DIR``
     - The SoC directory.
   * - ``DXRT_BOARD_DIR``
     - The board directory, ``DXRT_SOC_DIR`` followed by the board name. For
       ``host`` targets it equals ``DXRT_SOC_DIR``.
   * - ``DXRT_ARCH``
     - The ``arch`` of the matching ``soc.yaml`` subsystem entry.
   * - ``DXRT_BUILD_ARCH``
     - The canonical architecture of the build machine, such as ``x86_64`` or
       ``aarch64``; compared with ``DXRT_ARCH`` to decide on cross-compiling.
   * - ``DXRT_COMPAT_FAMILY``
     - The ``family`` of ``soc.yaml``.
   * - ``DXRT_TOOLCHAIN_VARIANT``, ``DXRT_TOOLCHAIN_ENV_REQUIRED``,
       ``DXRT_TOOLCHAIN_PREFIX``
     - The toolchain values for the platform; see `SoC YAML Syntax`_.

The Zephyr board variables are listed in `SoC YAML Syntax`_ and the
``DXRT_COMPAT_*`` variables in `Compatibility YAML Syntax`_.

.. _target-directory-cmake:

CMake Contract
--------------

The SoC ``CMakeLists.txt`` is optional. The framework adds it with
``add_subdirectory()`` only when the file exists:

* A framework SoC directory is added when it is the selected SoC.
* A package SoC directory is added through the package registry, and only
  when it is the selected SoC. Other SoCs of the package are not added. See
  `Package Layout`_.

The board ``CMakeLists.txt`` is optional too. The framework adds it with
``add_subdirectory()`` after the SoC directory, only when the file exists; a
SoC ``CMakeLists.txt`` does not add it.

A target may also define the ``dxrt::target`` library alias. The Zephyr test
application and the applications that ``datax-rt chain generate`` writes link
it when it exists. The optional ``test_support.cmake`` of the SoC directory
adds test-only wiring for Zephyr test builds; its inputs and rules are in
`Testing Target Support`_.

.. _target-directory-flash-hooks:

Flash Hooks
-----------

Two CMake target names are flash hooks. Both are optional.

``dxrt_flash``
  Writes the image of the build to the device.

``dxrt_pre_flash``
  A step that runs before flashing.

The board ``CMakeLists.txt`` defines them. A board may define ``dxrt_flash``
for some subsystems only, and may skip it when a tool is missing. The board
directories in the framework define ``dxrt_flash`` only; none defines
``dxrt_pre_flash``.

The ``cim.mk`` file that ``datax-rt chain generate`` writes looks for each
hook in the build and prints a message that it skipped the step when the hook
is not defined. A hand-written ``cim.mk`` may call ``dxrt_flash`` without that
check.

The ``posix`` platform defines both hooks as steps that do nothing. It does so
before the framework adds any target directory, so on ``posix`` the hooks
already exist when your target CMake code runs. A target that defines
``dxrt_flash`` itself guards the definition with
``if(NOT TARGET dxrt_flash)``.

.. _target-directory-board-files:

Board Files
-----------

``datax-rt chain generate`` looks in the board directory for the files that
are named after the target with each ``/`` replaced by ``_``. It copies them,
and each ``*.dtsi`` file in the directory of a found file, next to the
generated application, and only for targets on the ``zephyr`` platform. For
``DXRT_TARGET=acme_evk/acme100/m0`` it looks for ``acme_evk_acme100_m0.conf``
and ``acme_evk_acme100_m0.overlay``. The search covers the board directory and
its subdirectories, so a file can sit in a subdirectory. A missing file is not
an error.

Only code generation reads these files. No CMake code of the framework reads
them; a board ``CMakeLists.txt`` that needs a file refers to it itself.

On the ``zephyr`` platform the framework also puts the board directory on the
devicetree include path, so an application overlay can include a ``*.dtsi`` of
the board directory by name, such as ``#include "common.dtsi"``.

.. _target-directory-kconfig:

Kconfig
-------

The framework Zephyr module declares a single Kconfig entry, the ``Kconfig``
file in ``lib/target/alif/``. The module does not read a Kconfig file from any
other target directory.

A package target that needs Kconfig symbols ships its own Zephyr module; see
`Zephyr Module`_.

Related
-------

* `SoC YAML Syntax`_: the keys of ``soc.yaml``.
* `Compatibility YAML Syntax`_: the rules that remove modules from a target.
* `Package Layout`_: where a package keeps its targets.
* `Testing Target Support`_: wiring tests for a target.
* `About Targets`_: the reasoning behind the target model.

.. source-link-targets

.. _SoC YAML Syntax: soc-yaml.rst
.. _Add a Framework Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _Add a Package Target:
   ../../../doc/developer-guide/targets/add-a-target.rst
.. _About Targets: ../../../doc/explanation/targets.rst
.. _Glossary: ../../../doc/reference/glossary.rst
.. _Target Resolution: ../../../doc/reference/target-descriptors/target-resolution.rst
.. _SoC Directory: soc-yaml.rst#soc-directory
.. _Compatibility YAML Syntax: compatibility-yaml.rst
.. _Package Layout:
   ../../../doc/reference/package-descriptors/package-layout.rst
.. _Zephyr Module:
   ../../../doc/reference/package-descriptors/package-layout.rst#zephyr-module
.. _Testing Target Support:
   ../../../doc/reference/testing.rst#target-specific-test-support
