.. doc-type: tutorial; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-quick-start:

Quick Start
===========

.. description::

   Create a development workspace with Code in Motion, then build and run the
   hardware-free host_posix example.

In this tutorial you create a DataX-RT Framework workspace with
`Code in Motion (CIM)`_, and build and run ``host_posix``, an example that
needs no hardware. At the end you have a working environment for every other
example.

.. shared-prerequisites-start

Before You Begin
----------------

You need:

* A host listed in `Workspace Prerequisites`_: Linux, WSL2, or macOS. On
  macOS, the workspace ``Makefile`` also needs GNU make 4.2 or newer first on
  ``PATH``; the same page shows how to install it.
* ``sudo`` rights, because the first workspace installs host packages.
* CIM on your ``PATH``. Check with ``cim --version``; if the command is not
  found, follow `Install CIM`_ first.

.. shared-prerequisites-end

Create the Workspace
--------------------

#. Create and provision the workspace from the public framework repository:

   .. shell::

      $cim init \
        --source https://github.com/analogdevicesinc/datax-rt-framework.git \
        --target datax-rt-framework \
        --full

   You see CIM's progress while it clones the repositories and runs the
   install steps; the command ends without an error. CIM creates the
   workspace in ``~/dsdk-datax-rt-framework``, the default for the target.
   ``--full`` installs the host OS packages (using ``sudo``), the
   toolchains, the Python packages, and every install step of the manifest, so
   no separate ``make sdk-envsetup`` is needed.

To build local framework changes with workspace-managed dependencies instead,
follow `Use Your Own Framework Checkout`_.

.. shared-steps-start

Activate Your Shell
-------------------

#. Enter the workspace and activate the current shell:

   .. shell::

      $cd ~/dsdk-datax-rt-framework
      $source dxrt-setup.sh

   For shell profiles, scripts, and refreshing the environment, see `Activate
   the Workspace`_.

Build and Run the Example
-------------------------

#. List the examples and workspace commands:

   .. shell::

      $make sdk-help

   You see the workspace commands, the current example, the enabled package
   roots, and the list of available examples; ``host_posix`` is among them.

#. Show the commands of the ``host_posix`` example:

   .. shell::

      $make sdk-help DXRT_EXAMPLE=host_posix

   You see the same menu followed by the targets of ``host_posix``:
   ``host_posix``, ``host_posix-build``, ``host_posix-run``, and
   ``host_posix-clean``.

#. Build and run the example:

   .. shell::

      $make sdk-run DXRT_EXAMPLE=host_posix

Check the Result
----------------

The run is finite and exits with status zero. Framework log messages can
interleave, but the last lines are:

.. code-block:: text

   === All chain switching complete, shutting down ===
   Done!

If the command fails, look up the symptom in `Workspace Troubleshooting`_.
``ERROR: Unknown chain`` comes from the application itself: it requested a
chain ID that its pipeline does not define. The `Host POSIX Example`_ explains
the full output, how the application switches chains, and what it does.

.. shared-steps-end

What You Built
--------------

You created a provisioned CIM workspace, activated your shell in it, and built
and ran ``host_posix``. The same workspace builds and runs every other example.

Next Steps
----------

* Tutorials_: choose another guided example.
* `Build Your First External Package`_: follow a guided package walkthrough.
* `Use an External Package in a Workspace`_: add a package and build one of
  its examples.
* `Workspace Commands`_: look up the Make commands and selection variables.
* `Workspace Design`_: understand how CIM, west, and activation divide the
  work.
* `Workspace Guides <CIM Workspace_>`_: find the setup and activation guides.

.. source-link-targets

.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim

.. _activate the workspace: activate-workspace.rst

.. _build your first external package: ../../../examples/external_package/README.rst

.. _cim workspace: ../README.rst

.. _workspace design: workspace-design.rst

.. _tutorials: ../../../examples/README.rst

.. _host posix example: ../../../examples/host_posix/README.rst

.. _install cim: install-cim.rst

.. _use an external package in a workspace: use-external-package.rst

.. _use your own framework checkout: use-own-framework-checkout.rst

.. _workspace commands: workspace-commands.rst

.. _workspace prerequisites: prerequisites.rst

.. _workspace troubleshooting: troubleshooting.rst
