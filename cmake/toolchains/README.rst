.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-toolchains:

Toolchains
==========

This page lists the toolchain variants that the framework ships in this
directory, the rules that select one for a build, the inputs a variant needs,
and the rules for adding a variant. It is the reference for integrators who
configure a build and for contributors who add or change a variant. The
``toolchain`` entry that a target declares is described in `SoC YAML Syntax`_.
To add a target, see `Add a Framework Target`_ or `Add a Package Target`_. The
`Glossary`_ defines the terms.

.. _toolchains-variants:

Toolchain Variants
------------------

A toolchain variant is a directory ``cmake/toolchains/<variant>/`` of this
repository. The ``toolchain`` entry in a ``soc.yaml`` names the variant a
target needs for each platform.

.. list-table::
   :header-rows: 1
   :widths: 14 20 30 20 16

   * - Variant
     - Entry file
     - Inputs
     - Platforms in ``soc.yaml``
     - Framework selects it
   * - ``gcc``
     - ``toolchain.cmake``
     - None. The architecture and the optional cross-compiler ``triplet`` come
       from the target.
     - ``posix``, for ``host`` targets and for other ``posix`` targets
     - Yes
   * - ``maxim-sdk``
     - ``toolchain.cmake``
     - ``MAXIM_LIBRARIES`` (required), ``ARM_NONE_EABI_DIR`` (optional; the
       ``PATH`` is searched otherwise).
     - ``noos``, ``bm``
     - Yes
   * - ``alif-apss-linux``
     - ``toolchain.cmake``
     - ``ALIF_APSS_SYSROOT`` (required), ``DXRT_LLVM_BIN`` (optional). The
       file reads both from the environment only.
     - ``posix``
     - Yes
   * - ``arm-none-eabi``
     - ``target.cmake``, which includes ``generic.cmake``
     - ``CROSS_COMPILE``, from the CMake variable or cache, then the
       environment, then the Zephyr SDK, then the ``PATH``.
     - No framework ``soc.yaml``; a package target can declare it
     - No
   * - ``xt-clang``
     - ``target.cmake``, which includes ``generic.cmake``
     - ``DXRT_TOOLCHAIN_HOME``, or ``XTENSA_TOOLCHAIN_PATH`` and
       ``TOOLCHAIN_VER`` from the environment.
     - No framework ``soc.yaml``; a package target can declare it
     - No

The framework selects only the variants that ship a ``toolchain.cmake`` file;
`Toolchain Selection`_ describes how a build uses the others. Nothing includes
``maxim-sdk/generic.cmake``.

.. note::

   The ``arm-none-eabi`` file falls back to the Zephyr SDK when
   ``ZEPHYR_SDK_DIR`` is set. That fallback yields the compiler prefix
   ``arm-zephyr-eabi-``. The `Compiler Check`_ accepts only a name that
   starts with ``arm-none-eabi-``. A ``CROSS_COMPILE`` with that prefix, or
   ``arm-none-eabi-gcc`` on the ``PATH``, passes the check.

On the ``zephyr`` platform, a ``soc.yaml`` names the Zephyr toolchain variant
instead, for example ``zephyr``. Zephyr resolves it, so it has no directory
here. This holds for ``xt-clang`` too: on ``zephyr`` the name means Zephyr's
own toolchain variant, not the files in ``cmake/toolchains/xt-clang/``.

What ``maxim-sdk`` Provides
***************************

The ``maxim-sdk`` variant is more than a compiler lookup. Its
``toolchain.cmake`` file:

* finds the ``arm-none-eabi`` newlib compiler, linker, and binary utilities,
  from ``ARM_NONE_EABI_DIR`` or the ``PATH``;
* sets ``CMAKE_SYSTEM_NAME`` to ``Generic`` and the ``.elf`` executable suffix;
* sets the CPU and ABI flags of a Cortex-M4F with a hard-float ABI
  (``-mthumb -mcpu=cortex-m4 -mfloat-abi=hard -mfpu=fpv4-sp-d16``);
* sets the linker script to
  ``$MAXIM_LIBRARIES/CMSIS/Device/Maxim/<SOC>/Source/GCC/<soc>.ld``, where
  ``<soc>`` is the SoC name of the target.

The file hard-codes these flags; it applies to the Maxim Cortex-M4F SoCs only.

Both ``noos`` and ``bm`` platforms of a Maxim target use this variant, so
they share one file and one input, ``MAXIM_LIBRARIES``. A package target that
needs a different bare-metal compiler can declare ``arm-none-eabi`` instead;
see `Package Targets`_.

What ``alif-apss-linux`` Provides
*********************************

The ``alif-apss-linux`` variant builds Linux userspace for the Alif APSS, a
Cortex-A32. Its ``toolchain.cmake`` file:

* sets ``CMAKE_SYSROOT`` to ``ALIF_APSS_SYSROOT``, the musl sysroot of the
  Alif SDK, and stops with an error if the environment variable is not set;
* finds Clang and ``ld.lld`` in ``DXRT_LLVM_BIN``, or on the ``PATH``
  otherwise, and compiles for ``arm-poky-linux-musleabi``;
* sets the Cortex-A32 hard-float flags;
* links statically, because the Tiny Linux root file system has musl but no
  ``libstdc++`` or ``libgcc_s``;
* caches ``DXRT_POSIX_CXX_FLAGS`` as ``-nostdinc++ -fno-rtti -fno-exceptions``,
  the POSIX C++ flags without ``-ffreestanding``.

.. _toolchains-selection:

Toolchain Selection
-------------------

The framework selects the toolchain from the target before ``project()`` runs.
The rules depend on the platform. The variant in use is
``DXRT_TOOLCHAIN_VARIANT``. It defaults to the variant that the target's
``soc.yaml`` declares, and a CMake variable or cache entry overrides it. The
environment does not. The table lists where each item comes from.

.. _toolchains-precedence:

.. list-table:: Precedence of toolchain settings
   :header-rows: 1
   :widths: 20 20 18 20 22

   * - Item
     - ``-D`` or cache
     - Environment
     - ``soc.yaml`` default
     - Notes
   * - ``DXRT_TOOLCHAIN_VARIANT``
     - Wins
     - Ignored
     - Used when nothing else is set
     - Also holds for ``DXRT_TOOLCHAIN_ENV_REQUIRED``, the list of inputs.
   * - Each required input, such as ``MAXIM_LIBRARIES``
     - Wins; the variable before the cache
     - Used when no variable or cache entry exists
     - None; ``soc.yaml`` only names the input
     - The framework exports a variable or cache value to the environment.
   * - ``CMAKE_TOOLCHAIN_FILE``
     - Wins, including a preset ``toolchainFile``
     - Used when no variable exists
     - The file of the variant, if it exists
     - Not used on Zephyr.
   * - ``ZEPHYR_TOOLCHAIN_VARIANT``
     - Wins; the variable before the cache
     - Used when no variable or cache entry exists
     - The variant in use
     - Zephyr only.

Platforms Other Than Zephyr
***************************

The framework applies the first rule that matches.

#. If ``CMAKE_TOOLCHAIN_FILE`` is set as a CMake variable, a preset
   ``toolchainFile``, or an environment variable, the framework keeps that
   file. The CMake variable wins over the environment variable. If the file
   lies in this directory and belongs to a different variant than the target
   needs, configuration stops with an error.
#. Otherwise, if ``cmake/toolchains/<variant>/toolchain.cmake`` exists for the
   variant in use, the framework sets it as ``CMAKE_TOOLCHAIN_FILE``.
#. Otherwise, configuration stops with an error that asks you to pass
   ``CMAKE_TOOLCHAIN_FILE``.

The framework checks only ``CMAKE_TOOLCHAIN_FILE``. It does not read ``CC`` or
``CXX``. Rule 2 looks only in this directory, as `Package Targets`_ explains.

Zephyr
******

On the ``zephyr`` platform, the framework supplies defaults and keeps what the
application already set.

* ``ZEPHYR_TOOLCHAIN_VARIANT`` defaults to the variant in use. The framework
  passes it on unless the variant is the plain ``zephyr``, which is Zephyr's
  own default. A value that you set wins, whether it is a CMake variable, a
  cache entry such as ``-DZEPHYR_TOOLCHAIN_VARIANT=<variant>``, or an
  environment variable, checked in that order.
* With the ``xt-clang`` variant in use, the framework appends
  ``-nostartfiles`` to ``CMAKE_EXE_LINKER_FLAGS`` unless the flag is already
  there. The Xtensa toolchain injects simulation startup files that conflict
  with the startup code of Zephyr.
* ``BOARD`` comes from the Zephyr board in ``soc.yaml``. An explicit ``BOARD``
  is kept, and the framework warns if it differs from the declared board.
* With ``DXRT_ZEPHYR_AUTO_SELECT=OFF``, or when Zephyr is already loaded, the
  application owns the setup and the framework supplies none of these.

The ``CMAKE_TOOLCHAIN_FILE`` rules above do not apply on Zephyr.

The ``gcc`` Variant and Host Targets
************************************

The ``host`` targets use the ``gcc`` variant, so the rules for platforms other
than Zephyr apply. Other ``posix`` targets can declare ``gcc`` too, so the
file is not host-only.

The ``gcc`` file builds natively when the build and target architectures
match. When they differ, it cross-compiles for Linux with the ``triplet`` of
the ``soc.yaml``, and it stops with an error if the target declares none. The
only supported override is ``CMAKE_TOOLCHAIN_FILE``. Compiler variables are
not an override: the framework does not read ``CC`` or ``CXX``, and when the
architectures differ and no ``triplet`` is declared, the file stops before it
considers ``CMAKE_C_COMPILER`` or ``CMAKE_CXX_COMPILER``.

Package Targets
***************

A package cannot add a variant that the framework selects automatically,
because the framework searches only the ``cmake/toolchains`` directory of its
own checkout. A package target has two options.

* It declares a variant that the framework ships, with its own ``env`` inputs
  in its ``soc.yaml``. The framework then selects the file and requires those
  inputs as usual.
* It ships its own toolchain file, and you pass the file with
  ``-DCMAKE_TOOLCHAIN_FILE=<file>`` or a preset ``toolchainFile`` entry. Use
  this for a variant that ships no ``toolchain.cmake`` here. The framework
  then leaves the inputs to that file.

.. _toolchains-inputs:

Toolchain Inputs
----------------

A ``soc.yaml`` lists the inputs a variant needs in the ``env`` list of its
``toolchain`` entry. Before ``project()``, the framework reads each input from
a CMake variable, then the CMake cache, then the environment. If an input is
set nowhere, configuration stops and the error names it. The framework also
exports a value from a variable or the cache to the environment, so the
toolchain files and the vendor tools can read it there. `Environment
Variables`_ defines the ones that workspace activation exports.

The framework requires these inputs only for a toolchain file of its own.

* On platforms other than Zephyr, the framework requires the inputs when the
  toolchain file is any file under a variant directory of the framework's
  ``cmake/toolchains`` directory, ``cmake/toolchains/<variant>/``: the default
  that ``soc.yaml`` selects, one that an earlier configure cached, or one that
  you pass in ``CMAKE_TOOLCHAIN_FILE``. A
  toolchain file of your own owns its inputs.
* A required input that you pass as ``-D<NAME>=<value>`` reaches the
  toolchain file, also when you configure again.
* On Zephyr, the framework requires the inputs only when auto-selection is on,
  Zephyr is not yet loaded, and the variant in use equals the declared one.
  This includes the case where you set ``ZEPHYR_TOOLCHAIN_VARIANT`` to the
  declared value yourself. Another variant, or a Zephyr that is already
  loaded, owns its own inputs.

Compiler Check
--------------

After ``project()``, the framework checks that the active compiler matches the
target. The check is skipped when the project uses ``LANGUAGES NONE``. On
Zephyr, the framework does not check the compiler. It logs a warning when
``ZEPHYR_TOOLCHAIN_VARIANT`` is set and differs from the variant that
``soc.yaml`` declares.

* For ``arm-none-eabi`` and ``maxim-sdk``, the compiler name must start with
  ``arm-none-eabi-`` and ``CMAKE_SYSTEM_NAME`` must be ``Generic``.
* For ``xt-clang``, the compiler name must start with ``xt-clang``.
* For other variants, such as ``gcc`` and ``alif-apss-linux``, the framework
  logs that no compiler check exists.

For every non-Zephyr variant, the framework then compares the target
architecture, unless it is ``native``, with ``CMAKE_SYSTEM_PROCESSOR``. It
reads ``arm64`` as ``aarch64`` and ``amd64`` as ``x86_64``. A mismatch
stops configuration with an error that names the expected compiler and gives
a hint on how to select the toolchain.

.. _toolchains-adding-a-variant:

Adding a Variant
----------------

Only the framework can add a variant that the framework selects. `Package
Targets`_ describes what a package does instead. These rules apply.

* The file ``cmake/toolchains/<variant>/toolchain.cmake`` is the registration.
  If the file exists, the framework selects the variant for any target that
  declares it.
* The target declares the variant, and the inputs it needs, in the ``variant``
  and ``env`` keys of the ``toolchain`` entry of its ``soc.yaml``.
* The file must work when CMake loads it again for ``try_compile``. Read the
  inputs from the environment as well as from variables, and list the
  variables that must carry over in ``CMAKE_TRY_COMPILE_PLATFORM_VARIABLES``.
  The ``gcc`` and ``maxim-sdk`` files in this directory show the pattern.
* A new variant gets a compiler check only if you add one to the framework
  toolchain module. Without it, the framework logs that no check exists.

Related
-------

* `SoC YAML Syntax`_: the ``toolchain`` entry of a target.
* `Environment Variables`_: the variables that select and locate a toolchain.

.. source-link-targets

.. _SoC YAML Syntax: ../../lib/target/doc/soc-yaml.rst
.. _Add a Framework Target:
   ../../doc/developer-guide/targets/add-a-target.rst
.. _Add a Package Target:
   ../../doc/developer-guide/targets/add-a-target.rst
.. _Glossary: ../../doc/reference/glossary.rst
.. _Environment Variables: ../../doc/reference/environment-variables.rst
