.. doc-type: landing; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-workspace:

Development Workspace
=====================

Complete setup, activation, and integration tasks in the DataX-RT development
workspace. The workspace is provisioned with `Code in Motion (CIM)`_;
the guides below assume the task you want to perform is already clear.
The recommended approach is to run CIM directly on your host system.
For a guided first build using this approach, follow the `Quick Start`_.

Workspace Tasks
---------------

* `Install or Update CIM <Install CIM_>`_: prepare the workspace provisioning
  tool.
* `Activate the Workspace`_: set up shell activation for workspace commands
  and direct tools.
* `Use Your Own Framework Checkout`_: develop local framework changes with
  workspace-managed dependencies.
* `Use an External Package in a Workspace`_: expose a package's examples and
  Make targets.
* `Troubleshoot the Workspace <Workspace Troubleshooting_>`_: diagnose and
  repair setup or activation failures.

Guided Tutorial
---------------

* `Build Your First External Package`_: add, build, and run a small package
  example step by step.

Reference
---------

* `Workspace Prerequisites`_: supported hosts and required tools.
* `Workspace Layout`_: manifest files, workspace directories, and
  environment files.
* `Workspace Commands`_: Make commands, variables, and how examples and
  packages plug in.
* `Environment Variables`_: variables the workspace and build system read.

Background
----------

* `Workspace Design`__: how CIM and west share the work, and why the
  workspace is built the way it is.

.. source-link-targets

.. _Quick Start: doc/quick-start.rst
.. _Install CIM: doc/install-cim.rst
.. _Activate the Workspace: doc/activate-workspace.rst
.. _Use Your Own Framework Checkout: doc/use-own-framework-checkout.rst
.. _Use an External Package in a Workspace: doc/use-external-package.rst
.. _Build Your First External Package: ../../examples/external_package/README.rst
.. _Workspace Troubleshooting: doc/troubleshooting.rst
.. _Workspace Prerequisites: doc/prerequisites.rst
.. _Workspace Layout: doc/workspace-layout.rst
.. _Workspace Commands: doc/workspace-commands.rst
.. _Environment Variables: ../../doc/reference/environment-variables.rst
.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim
__ doc/workspace-design.rst
