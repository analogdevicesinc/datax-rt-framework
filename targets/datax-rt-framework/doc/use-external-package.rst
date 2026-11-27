.. doc-type: how-to; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-use-external-package:

Use an External Package in a Workspace
======================================

.. description::

   Add an existing package to an activated development workspace so its
   examples and Make targets are available to workspace commands.

Add an existing package to an activated development workspace so that its
examples and Make targets are available to workspace commands.

Prerequisites
-------------

* An activated workspace; see `Activate the Workspace`_.
* A local package root containing ``dxrt-package.yaml``, a ``targets/``
  directory, or ``modules/CMakeLists.txt``. Use the package root, not its
  parent directory.
* For building an example, the SDKs and tools required by that example.
  Adding a package path does not install its dependencies.

Add the Package to the Current Shell
------------------------------------------

For a package at ``~/my-package``, enter the workspace and extend
``DATAX_RT_PACKAGE_PATH``, preserving its existing package paths:

.. shell::

   $cd ~/dsdk-datax-rt-framework
   $export DATAX_RT_PACKAGE_PATH="$HOME/my-package${DATAX_RT_PACKAGE_PATH:+:$DATAX_RT_PACKAGE_PATH}"

Check Package Discovery
-----------------------

Run the workspace help command:

.. shell::

   $make sdk-help

The ``Package roots:`` line includes the package root. Its example
directories appear under ``Available examples and apps:``. No workspace
Makefile regeneration is needed.

The ``datax-rt`` CLI does not read ``DATAX_RT_PACKAGE_PATH``. To validate or
generate a chain that uses the package's nodes or targets, prefix the
command with ``DXRT_EXTRA_MODULES`` set to its ``modules/`` directory and
``DXRT_EXTRA_TARGETS`` set to its ``targets/`` directory. Node descriptors
under the package's ``targets/`` directory are found only through
``DXRT_EXTRA_MODULES``. Do not export the variables in the shell; see
`Package Discovery`_.

Build a Package Example
-----------------------

Inspect and build one example listed by the help menu:

.. shell::

   $make sdk-help DXRT_EXAMPLE=<example-name>
   $make sdk-build DXRT_EXAMPLE=<example-name>

Complete any example-specific prerequisites first. For a multi-target
example, supply ``DXRT_TARGET`` as described by its help menu.

Keep the Package Available After Activation
------------------------------------------------

To retain the package across shell activation, add the same export with the
absolute package path to your user customization file,
``${XDG_CONFIG_HOME:-$HOME/.config}/datax-rt/config``. Re-source
``dxrt-setup.sh`` and check ``make sdk-help`` again.

`Activate the Workspace`_ describes creating this file and refreshing the
environment. Shared product or team defaults belong in target environment
layers rather than an individual user's configuration.

If Discovery or the Build Fails
------------------------------------

* An invalid-root diagnostic means the path does not identify a package
  root accepted by workspace Make; check the path and package contents.
* A listed example without build or help commands needs the corresponding
  targets in its ``cim.mk``.
* A build failure after discovery may require additional SDKs, tools, or
  example configuration. Follow the package's example guide.

Next Steps
----------

* `Build Your First External Package`_: follow a guided walkthrough that uses a
  sample package.
* `Workspace Commands`_: look up the rules for exposing packages to workspace
  Make.
* `Package Discovery`_: see how CMake discovers packages, which is not
  identical to the set exposed through workspace Make, and what the CLI reads.

.. source-link-targets

.. _activate the workspace: activate-workspace.rst

.. _build your first external package: ../../../examples/external_package/README.rst

.. _workspace commands: workspace-commands.rst#package-make-integration

.. _package discovery: ../../../doc/reference/package-descriptors/package-discovery.rst
