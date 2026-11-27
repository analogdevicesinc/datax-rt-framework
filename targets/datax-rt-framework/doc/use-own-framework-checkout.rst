.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-use-own-framework-checkout:

Use Your Own Framework Checkout
===============================

.. description::

   Build a local framework checkout using a development workspace's
   dependencies instead of a manifest-selected framework clone.

The standard CIM bootstrap is the recommended setup for most users. Use this
contributor-focused variant when you need workspace-managed dependencies to
build uncommitted changes from your local framework checkout. It creates a new
workspace; it does not replace a checkout in an existing one.

Prerequisites
-------------

* Install CIM and meet the `Workspace Prerequisites`_.
* An existing local framework checkout.

Run these steps in a fresh terminal that has not activated another workspace.
Inherited workspace variables can direct Make commands to a different
workspace.

Set ``DXRT_SOURCE`` to that checkout; CIM reads its target definition, and the
workspace will use the same checkout as its framework source:

.. shell::

   $DXRT_SOURCE="/path/to/datax-rt-framework"

Create a Workspace Around the Checkout
------------------------------------------

#. Create the workspace without the manifest-selected framework clone:

   .. shell::

      $cim init \
        --source "$DXRT_SOURCE" \
        --target datax-rt-framework \
        --workspace ~/dsdk-datax-rt-framework \
        --exclude-group datax-rt

   ``--workspace`` fixes the directory the following steps use; without it,
   CIM names the workspace after the target.

#. Link the local checkout into the workspace:

   .. shell::

      $ln -s "$DXRT_SOURCE" \
        ~/dsdk-datax-rt-framework/datax-rt-framework

#. Generate the workspace Makefile and provision the workspace:

   .. shell::

      $cd ~/dsdk-datax-rt-framework
      $cim makefile
      $cim install os-deps --yes
      $make sdk-envsetup

   .. important::

      ``--full`` is omitted because provisioning needs the framework checkout
      that the link supplies. CIM records the excluded group, so
      ``cim makefile`` keeps the manifest-selected framework clone excluded.

#. Activate the workspace and verify that the framework path resolves to your
   checkout:

   .. shell::

      $source dxrt-setup.sh
      $cd "$DATAX_RT_FRAMEWORK_ROOT"
      $pwd -P

   The command prints the absolute path of your local framework checkout.

If setup fails, see `Workspace Troubleshooting`_.

Verify a Build
--------------

From the workspace root, build a hardware-free example using your checkout:

.. shell::

   $cd ~/dsdk-datax-rt-framework
   $make sdk-build DXRT_EXAMPLE=host_posix

A successful command exits with status zero. The earlier ``pwd -P`` check
confirms which framework source the workspace uses.

Next Steps
----------

* Use `Workspace Commands`_ to build or test the selected example.
* See `Workspace Layout`_ for the files and directories CIM creates.

.. source-link-targets

.. _workspace commands: workspace-commands.rst

.. _workspace layout: workspace-layout.rst

.. _workspace prerequisites: prerequisites.rst

.. _workspace troubleshooting: troubleshooting.rst
