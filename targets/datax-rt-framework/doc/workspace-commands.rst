.. doc-type: reference; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-workspace-commands:

Workspace Commands
==================

.. description::

   Syntax of the workspace Make commands, the CIM options that create a
   workspace, the selection variables, and the example and package extension
   points.

Command syntax, selection variables, and extension points for the DataX-RT
Framework workspace, which `Code in Motion (CIM)`_ provisions, for application
developers and integrators. Make commands run from the workspace
root, or with ``make -C <workspace>``.

Build, test, run, flash, and clean commands require activation; see `Activate
the Workspace`_. Setup and help commands can run without activation:
``sdk-envsetup``, ``install-*``, ``sdk-help``, ``*-help``,
``datax-rt-framework-west-*``, and
``datax-rt-framework-zephyr-pip-deps``.

CIM Target and Version Options
------------------------------

``list-targets`` lists repository targets; adding ``--target`` lists the
versions of that target:

.. shell::

   $DXRT_SOURCE="<framework repository URL or local checkout path>"
   $cim list-targets --source "$DXRT_SOURCE"
   $cim list-targets --source "$DXRT_SOURCE" --target datax-rt-framework

Workspace creation takes the same source, a target name, and an optional
version:

.. shell::

   $cim init \
     --source "$DXRT_SOURCE" \
     --target <target> \
     --version <version> \
     --full

.. list-table::
   :header-rows: 1
   :widths: 20 25 55

   * - Option
     - Value
     - Effect
   * - ``--source``
     - Repository Git URL or local checkout path
     - Selects where CIM reads the target definition.
   * - ``--target``
     - Target name
     - Selects the target to list or create. With ``list-targets``, lists that
       target's versions.
   * - ``--version``
     - Branch or tag
     - Selects the target version. Without it, CIM uses the target's default
       version.
   * - ``--workspace``
     - Directory
     - Sets the workspace location. Without it, CIM creates the workspace in
       ``~/dsdk-<target>``.
   * - ``--full``
     - None
     - Provisions the workspace, as in the `Quick Start`_.

.. _cim-own-checkout:

Framework Checkout Selection
****************************

``--source`` selects where CIM reads the target definition; it does not
replace the framework clone selected by the manifest. The `own-checkout
guide`_ covers using an existing checkout as the workspace's framework source.

Provisioned Python Tools
------------------------

Normal setup uses the ``minimal`` profile, which installs west and CMake
``3.31.10``. uv provisions the workspace-local Python interpreter and virtual
environment. The framework CLI and Zephyr requirements are installed during
checkout and SDK setup.

Command Discovery
-----------------

The help menu lists the available examples and workspace commands. Passing
``DXRT_EXAMPLE`` appends the selected example's commands:

.. shell::

   $cd ~/dsdk-datax-rt-framework
   $make sdk-help DXRT_EXAMPLE=host_posix

The example name can be any entry listed by the help menu.

Workspace Make Targets
----------------------

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Command
     - Description
   * - ``make sdk-envsetup``
     - Provision the whole workspace: run ``install-sdk-deps``, then
       ``install-project-setup``.
   * - ``make install-sdk-deps``
     - Prepare the environment file, Python, toolchains, and Zephyr workspace.
       Needs the framework checkout in the workspace, because the framework is
       the west manifest repository.
   * - ``make install-project-setup``
     - Install the framework checkout's tools only: the ``datax-rt`` CLI as an
       editable package, its shell completion, and the YAML schemas. Rerun it
       after switching checkouts.
   * - ``make install-env-vars``
     - Run the ``env-vars`` install step, which rewrites ``dxrt-env.sh`` and
       ``dxrt-envcleanup.sh``. Re-source ``dxrt-setup.sh`` afterwards.
   * - ``make sdk-build DXRT_EXAMPLE=<name>``
     - Build the selected example.
   * - ``make sdk-clean DXRT_EXAMPLE=<name>``
     - Clean the selected example.
   * - ``make sdk-test``
     - Run the host unit and integration tests (``cmake --workflow --preset
       tests-linux``).
   * - ``make sdk-run DXRT_EXAMPLE=<name>``
     - Build and run or deploy the selected example.
   * - ``make sdk-flash DXRT_EXAMPLE=<name>``
     - Flash the selected embedded example.
   * - ``make sdk-help DXRT_EXAMPLE=<name>``
     - Show workspace and example-specific commands.

Host-only examples do not define a flash target. For an embedded example, run
``sdk-flash`` after building and complete any required hardware preparation
described by that example's appended help menu. Multi-variant examples expose
additional commands in their appended help menu. Generated applications add
build, flash, run, and clean targets named after the app, but no help
command.

Example and Target Selection
----------------------------

Make accepts selection variables as command-line assignments, for example
``make sdk-build DXRT_EXAMPLE=host_posix``.

Command-line assignments take precedence over the activated environment for
that invocation. Shell-wide settings belong in the activated environment or
the user customization file; see `Activate the Workspace`_.

Use ``DXRT_EXAMPLE`` to select the example or app. For a multi-target example,
pass ``DXRT_TARGET`` to select one of the values reported by its help
menu; there is no workspace-wide target default.

To expose package examples, extend ``DATAX_RT_PACKAGE_PATH``.
The workspace includes the framework's in-tree package root, listed in the
manifest, by default;
see Packages_ for workspace Make's discovery rules.

``sdk-run`` and ``sdk-flash`` always act on a single example: ``DXRT_EXAMPLE``,
or ``host_posix`` when it is not set.

.. note::

   For ``sdk-build`` and ``sdk-clean``, an explicit ``DXRT_EXAMPLE``
   assignment changes the scope of the command. Without a command-line or
   environment override, ``sdk-build`` builds all discovered examples and
   apps, including package examples and all boards of multi-board examples.
   ``sdk-clean`` removes the framework's entire ``build/`` directory.
   With an override, these commands act on the selected example.
   ``DXRT_TARGET`` further selects a target where the example supports it.

.. _cim-manifest-variables:

Manifest Variables
------------------

CIM renders every entry of the manifest's ``variables:`` section into the
workspace ``Makefile`` as ``NAME ?= value``, so an exported environment
variable or a command-line assignment of the same name takes precedence. Most
are toolchain versions and workspace paths that the install steps use.

``DXRT_WEST_MANIFEST_FILE``, default ``zephyr/west.yml``, selects the west
manifest within the framework checkout that workspace setup uses. Only
``datax-rt-framework.mk`` reads it, and activation does not export it. An
extending target can override it. Setup refuses to switch an existing
``zephyr-ws`` to another manifest.

Example Make Integration
------------------------

Each example provides a ``cim.mk`` file, a thin Make wrapper around the
example's CMake project. It defines the example's own ``<name>-build``,
``<name>-clean``, ``<name>-run``, and ``<name>-help`` targets, plus
``<name>-pre-flash`` and ``<name>-flash`` for embedded examples. Each
``sdk-<command>`` dispatches to ``<name>-<command>`` for the example named by
``DXRT_EXAMPLE``. The example's targets run CMake directly: ``cmake -S`` and
``-B`` to configure the example's build directory with CMake's selected
generator, then ``cmake --build``. The development container sets
:envvar:`CMAKE_GENERATOR` to ``Ninja`` so the wrapper matches the presets;
outside that environment the wrapper keeps the system/default generator. The
corresponding preset, when run from the example's own directory, uses the same
source and binary directory. To reuse that directory after changing the
source, generator, or cached inputs, use the example's clean target or the
other reset methods in
:ref:`cmake-build-directories`; do not maintain a second Make-only layout.
Multi-variant examples build or flash each variant in the required order.

``datax-rt-framework.mk`` first includes the optional ``cim.mk`` of each
enabled package root (see Packages_). It then includes the ``cim.mk`` of each
directory in ``datax-rt-framework/examples/`` except for the
``examples/external_package/`` tutorial container, and of each directory in
``apps/``, in sorted order. It follows with those in the ``examples/`` of each
enabled package. The tutorial container is excluded from automatic example
discovery; it can be enabled as a package by adding its directory to
``DATAX_RT_PACKAGE_PATH``. Other ``.mk`` files are not included. An entry
without package markers is an error. Adding an example needs no
regeneration of the workspace Makefile.

.. _Packages:

Package Make Integration
------------------------

Workspace Make exposes packages listed in ``DATAX_RT_PACKAGE_PATH``.
Each entry must be a package root, as defined in `Package Discovery`_, not a
parent directory holding several packages. Invalid roots stop Make with a
diagnostic. Repeated roots are included once. Packages available only through
registries or fallback discovery do not automatically contribute workspace
examples.

For each enabled package, ``datax-rt-framework.mk`` includes the package's
optional ``cim.mk``, which can add targets to the workspace, and the ``cim.mk``
of every directory in its ``examples/``. Those examples then join ``make
sdk-build`` and ``make sdk-help``, which also prints the enabled package roots.
`Use an External Package in a Workspace`_ covers adding a root, checking
discovery, and building a package example.

The public workspace enables the framework's in-tree package root, listed in
the manifest, by default. Extended manifests can supply additional roots
through environment layers. Each example selects its own build dependencies with
``DXRT_REQUIRED_PACKAGE_IDS``; no separate Make package-ID list is needed.
Exposing a package to workspace Make does not automatically add it as a
dependency of every example.

Make Targets of a Generated Application
---------------------------------------

The Codegen CLI (``datax-rt``) writes ``apps/<name>/cim.mk``, and workspace
Make includes it. Make must run from the workspace root, because it includes
``apps/*/cim.mk`` relative to its working directory. These targets exist for
each generated application:

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Target
     - Effect
   * - ``<name>``
     - Alias for ``<name>-run``.
   * - ``<name>-build``
     - Builds every target of the application.
   * - ``<name>-pre-flash``
     - Prepares the flash step.
   * - ``<name>-flash``
     - Flashes the application.
   * - ``<name>-run``
     - Builds, pre-flashes, flashes, and, for a host application, runs it.
   * - ``<name>-clean``
     - Removes the build output.
   * - ``<name>-<id>-build``, ``-flash``, ``-clean``
     - The same steps for one target ``<id>``.

``make sdk-build DXRT_EXAMPLE=<name>`` also builds the application. There is
no ``<name>-help`` target.

.. warning::

   ``make <name>`` runs ``<name>-run``. On a board, it flashes the hardware.

`Generate and Build an App with the Codegen CLI`_ shows the full flow.

Related
-------

* `Quick Start`_: create a workspace and run an example.
* `Activate the Workspace`_: activate the shell the build commands need.
* `Use an External Package in a Workspace`_: expose a package's examples to
  these commands.
* `Package Discovery`_: the discovery rules of CMake and the places the CLI
  reads.

.. source-link-targets

.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim

.. _activate the workspace: activate-workspace.rst

.. _package discovery: ../../../doc/reference/package-descriptors/package-discovery.rst

.. _generate and build an app with the codegen cli: ../../../doc/user-guide/cli-guide.rst

.. _quick start: quick-start.rst

.. _own-checkout guide: use-own-framework-checkout.rst

.. _use an external package in a workspace: use-external-package.rst
