.. doc-type: reference; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _environment-variables:

Environment Variables
=====================

.. description::

   Environment variables that the framework build, the Codegen CLI, and a
   workspace read: paths, build configuration, package locations, and
   activation.

This page lists the environment variables that the framework build, its
:term:`Codegen CLI` (``datax-rt``), and a :cim:`CIM <#>` workspace read, for
application developers, integrators, and contributors. Target-specific
toolchain variables belong in the documentation of the :term:`package` that
provides the :term:`target`.

Framework and Workspace Paths
-----------------------------

.. envvar:: DATAX_RT_FRAMEWORK_ROOT

   Framework source checkout used by CLI tools and workspace scripts. The
   CLI finds no framework or package descriptors without it; see
   :ref:`package-discovery-cli`.

.. envvar:: DATAX_RT_FRAMEWORK_WORKSPACE

   Workspace root used for build package discovery and generated applications
   under ``apps/``. Workspace Make compares it with its own workspace, after
   resolving symbolic links, to decide whether the shell is activated for
   this workspace.

.. envvar:: WORKSPACE

   Workspace root: the directory that contains the sourced ``dxrt-setup.sh``.
   Activation exports it under Bash or Zsh; set it explicitly under other
   shells.

.. envvar:: CMAKE_PREFIX_PATH

   Standard CMake search prefixes. Include the framework's ``cmake/``
   directory to make ``find_package(DataxRtFramework)`` available. Workspace
   activation prepends the framework's ``cmake/`` and the workspace's
   ``cmake-packages/`` directories.

.. envvar:: DXRT_EXTRA_PATH

   Colon-separated directories that workspace activation prepends to ``PATH``.
   Extending targets set it in their ``dxrt-env.d`` layer.

.. envvar:: DXRT_EXTRA_LD_LIBRARY_PATH

   Colon-separated directories that workspace activation prepends to
   ``LD_LIBRARY_PATH``. Extending targets set it in their ``dxrt-env.d`` layer.

.. note::

   CMake uses the checkout containing the located
   ``DataxRtFrameworkConfig.cmake`` and exposes it as
   ``DataxRtFramework_SOURCE_DIR``. Exporting
   :envvar:`DATAX_RT_FRAMEWORK_ROOT` does not redirect an already located
   config. Select another checkout through :envvar:`CMAKE_PREFIX_PATH` or
   ``DataxRtFramework_DIR``.

In a CIM workspace, ``source dxrt-setup.sh`` exports these variables;
:ref:`cim-activate-workspace` describes activation.

``DATAX_RT_FRAMEWORK_DIR``, the framework checkout, and ``MSDK_DIR``, the Maxim
SDK checkout, are variables of the generated workspace ``Makefile``; activation
does not export them. When ``DATAX_RT_FRAMEWORK_DIR`` is exported as you
activate, ``DATAX_RT_FRAMEWORK_ROOT`` defaults to it. ``dxrt_envcleanup``
unsets both names along with the activation variables.

Workspace Toolchain Paths
-------------------------

Activation also exports the toolchain and Zephyr paths of the workspace. The
values below are relative to the workspace root, ``$WORKSPACE``. For how a
build ranks them against ``-D`` options, see :ref:`toolchains-precedence`:

.. envvar:: ZEPHYR_WORKSPACE

   ``zephyr-ws``: the nested west workspace.

.. envvar:: ZEPHYR_BASE

   ``zephyr-ws/zephyr``: the Zephyr source tree; see
   :ref:`toolchains-selection`.

.. envvar:: ZEPHYR_SDK_DIR

   ``toolchains/zephyr-sdk``: the Zephyr SDK.

.. envvar:: ZEPHYR_SDK_INSTALL_DIR

   ``toolchains/zephyr-sdk``: the same Zephyr SDK, under the name Zephyr reads.

.. envvar:: ARM_NONE_EABI_DIR

   ``toolchains/arm-none-eabi``: the Arm GNU toolchain. Activation prepends its
   ``bin/`` to ``PATH``.

.. envvar:: MAXIM_LIBRARIES

   ``toolchains/msdk/Libraries``: the Maxim SDK libraries.

.. envvar:: JLINK_DIR

   ``toolchains/jlink``: the SEGGER J-Link tools. Activation prepends it to
   ``PATH``.

.. envvar:: ALIF_SETOOLS_DIR

   ``toolchains/alif-setools``: the Alif Security Toolkit.

.. envvar:: ALIF_APSS_IMAGES

   ``toolchains/alif-apss``: the Alif E8 application-processor base and tiny
   images.

.. envvar:: ALIF_APSS_SYSROOT

   ``toolchains/alif-apss/sysroot``: the Alif E8 Linux sysroot.

.. envvar:: CRAMFS_TOOLS_DIR

   ``toolchains/cramfs-tools``: the cramfs image tools, built on Linux hosts
   only.

.. envvar:: DXRT_LLVM_BIN

   ``toolchains/llvm/bin``: the LLVM tools. Activation prepends it to ``PATH``
   when that directory exists.

Activation also prepends the ``bin/`` directory of :envvar:`DXRT_VENV`, the
workspace ``toolchains/uv`` and ``toolchains/ccache`` directories when they
hold the tool, and the framework's ``scripts/`` directory to ``PATH``, and
``$CARGO_HOME/bin`` when an extending target sets ``CARGO_HOME``.

Build Configuration
-------------------

.. envvar:: CMAKE_GENERATOR

   CMake generator selected before the first configure, such as ``Ninja`` or
   ``Unix Makefiles``. The development and CI container sets ``Ninja`` so its
   plain CMake commands match the checked-in presets. Outside that container,
   CMake uses its platform default when this variable is unset. The value is
   stored in the binary directory's cache and cannot be changed by a normal
   reconfigure; see :ref:`cmake-build-directories`.

.. envvar:: CMAKE_BUILD_PARALLEL_LEVEL

   Number of jobs ``cmake --build`` runs at once. Workspace activation sets it
   to the number of online CPUs when it is unset, so Makefile builds run in
   parallel as Ninja builds do; the Makefile generator otherwise runs one job,
   and ``--parallel`` without a count runs unlimited ones. Set your own value
   in the shell before activating or in the user customization file, for
   example to leave memory for other applications. ``dxrt_envcleanup`` unsets
   it only when activation set it.

.. envvar:: DXRT_PLATFORM

   Build platform: ``posix``, ``zephyr``, ``bm``, or ``noos``. Frozen at the
   first ``find_package(DataxRtFramework)``; see
   :ref:`target-resolution-frozen-inputs`.

.. envvar:: DXRT_TARGET

   Target identifier, such as ``acme_evk/acme100/m0``, provided by the
   framework or a discovered package. The accepted forms are in
   :ref:`soc-yaml-target-identifier`. Frozen at the first
   ``find_package(DataxRtFramework)``; see
   :ref:`target-resolution-frozen-inputs`.

.. envvar:: DXRT_LOG_LEVEL

   Logging verbosity as a number from ``0`` (none) to ``4`` (debug); the
   levels are listed in :doc:`logging`. CMake defaults to ``3``; the Python CLI
   defaults to ``1`` and its ``--verbose`` option overrides this setting.

CMake stores these values in the binary directory's cache. When changing a
frozen build input or a cached option, reset that directory before configuring
again; see :ref:`cmake-build-directories`.

.. envvar:: DXRT_VENV

   Python virtual environment used by the build. Falls back to ``VIRTUAL_ENV``
   when unset. When no virtual environment is given, the build resolver uses
   ``<framework>/../.venv/bin/python3`` if it exists. Workspace activation
   exports ``$WORKSPACE/.venv``.

   The Python interpreter selected for the build resolver is also used by
   Zephyr and other build tools unless ``Python3_EXECUTABLE`` is explicitly
   set. This keeps workspace Python dependencies available even without
   activating the virtual environment in the shell.

   To use another interpreter, pass the CMake variable
   ``-DDXRT_PYTHON_EXECUTABLE=<python>``; it is not read from the environment
   and overrides this variable. The interpreter must be at least the version
   the resolver requires, or configuration stops.

For inputs read through ``dxrt_get()``, the first non-empty value wins:

#. A normal CMake variable set before the framework is loaded.
#. A CMake cache entry (``-D`` or preset ``cacheVariables``).
#. The environment variable.
#. The caller's default.

Environment values are not copied into the CMake cache. Environment path lists
use the host's path-list separator (``:`` on Linux).

Other inputs follow the same rule: ``DXRT_ZEPHYR_AUTO_SELECT`` (default
``ON``), ``ZEPHYR_TOOLCHAIN_VARIANT``, ``ZEPHYR_EXTRA_MODULES`` (merged with
the framework and package roots), ``DXRT_WITH_PROFILING``,
``DXRT_PROFILING_CTF``, ``DXRT_PROFILING_BM_UART_ID`` and
``DXRT_PROFILING_PEERS``; the profiling inputs are described in
:doc:`profiling`.

Package Discovery
-----------------

These variables set where package discovery looks.

.. envvar:: DATAX_RT_PACKAGE_PATH

   Adds package roots outside the conventional checkout locations. Separate
   entries with the host's path-list separator (``:`` on Linux). Each entry
   must name one package directory, not its parent.

For example:

.. shell::

   $export DATAX_RT_PACKAGE_PATH=/path/to/package-a:/path/to/package-b

Registry files list package roots in JSON. Override their locations with:

.. envvar:: DATAX_RT_WORKSPACE_PACKAGE_REGISTRY

   Workspace registry file. Defaults to ``<workspace>/.dataxrt/packages.json``.

.. envvar:: DATAX_RT_PACKAGE_REGISTRY

   User registry file. The default depends on the host:

   * Linux: ``$XDG_DATA_HOME/dataxrt/packages/registry.json``, with
     ``~/.local/share`` when ``XDG_DATA_HOME`` is unset.
   * macOS: ``~/Library/Application Support/dataxrt/packages/registry.json``.
   * Windows: ``%LOCALAPPDATA%\dataxrt\packages\registry.json``.

.. envvar:: DATAX_RT_PACKAGE_<DIRECTORY>_ROOT

   Stable package location that workspace manifests can export for preset
   includes. This does not select the package or add it to discovery by itself:
   manifests contribute the same root to :envvar:`DATAX_RT_PACKAGE_PATH`
   separately. See :ref:`cim-environment-layers` for generation, precedence,
   and append behavior.

The Codegen CLI reads package descriptors only from the framework checkout and
these two lists:

.. envvar:: DXRT_EXTRA_MODULES

   Colon-separated module descriptor directories, such as the ``modules/``
   directory of a package outside the framework. The Codegen CLI reads them in
   addition to the framework's; the build also loads each one as a module
   root.

.. envvar:: DXRT_EXTRA_TARGETS

   Colon-separated target descriptor directories, such as the ``targets/``
   directory of a package outside the framework. Only the Codegen CLI reads
   it. The build does not read it and warns if it is set; provide package
   targets to the build through :envvar:`DATAX_RT_PACKAGE_PATH`. The full
   matrix is in :ref:`package-discovery-readers`.

The build's sources and their precedence, the registry files, and the
selection rules are specified in :ref:`package-discovery`; the places the
Codegen CLI reads are in :ref:`package-discovery-cli`.

Toolchain Selection
-------------------

The rules that select a toolchain, including the ``CMAKE_TOOLCHAIN_FILE`` and
``ZEPHYR_TOOLCHAIN_VARIANT`` overrides, are in :ref:`toolchains-selection`.

User Customization File
-----------------------

Workspace activation sources the user customization file when it exists. Its
path is ``$XDG_CONFIG_HOME/datax-rt/config`` when ``XDG_CONFIG_HOME`` is
non-empty, or ``$HOME/.config/datax-rt/config`` otherwise. When activation
reads it is described in :ref:`cim-activate-workspace`.

Related
-------

* :doc:`package-descriptors/package-discovery`: how the package variables are
  used.
* :doc:`target-descriptors/toolchains`: toolchain selection and inputs.
* :doc:`target-descriptors/target-resolution`: how the build resolves the
  target.
