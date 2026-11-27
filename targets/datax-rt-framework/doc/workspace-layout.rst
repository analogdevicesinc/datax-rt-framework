.. doc-type: reference; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-workspace-layout:

Workspace Layout
================

Files and directories in the ``datax-rt-framework`` target of
`Code in Motion (CIM)`_ and in its generated workspace, for application
developers and integrators. `Workspace Design`__ explains their
roles and relationships.

Target Definition
-----------------

The target directory contains the manifest, dependency lists, and activation
script used to create the workspace.

.. code-block:: text

   targets/datax-rt-framework/
     sdk.yml                   manifest: variables, toolchains, install steps, gits
     os-dependencies.yml       host OS packages per distribution
     python-dependencies.yml   Python packages for the workspace .venv
     dxrt-setup.sh             activation script copied into the workspace
     README.rst                directory entry point
     doc/                      guides published on the documentation site

Workspace Directory Tree
------------------------

The CIM workspace contains a nested west workspace named ``zephyr-ws``,
matching the Platform SDK layout. Toolchains and environment files stay at
the CIM workspace root:

.. code-block:: text

   ~/dsdk-datax-rt-framework/
     datax-rt-framework/   framework checkout
     zephyr-ws/
       .west/              west configuration selecting the tracked manifest
       datax-rt-framework/ symlink to the framework checkout above
       zephyr/             Zephyr checkout managed by west
       modules/            dependencies managed by west
     toolchains/           compilers, SDKs, uv, and other host-specific tools
     apps/                 generated application sources and cim.mk files
     .venv/                workspace Python environment
     dxrt-setup.sh         shell activation script
     dxrt-envcleanup.sh    generated unset commands used by dxrt_envcleanup
     dxrt-env.sh           generated environment variables
     dxrt-env.d/           optional extra environment files
     Makefile              CIM workspace commands

``~/dsdk-datax-rt-framework`` is the default location for the target;
``cim init --workspace <dir>`` selects another one.

Shell examples use this default path unless stated otherwise. The workspace
root contains ``dxrt-setup.sh`` and the workspace ``Makefile``; the framework
source is one level below it, at
``~/dsdk-datax-rt-framework/datax-rt-framework``. Activation exports these as
``DATAX_RT_FRAMEWORK_WORKSPACE`` and
``DATAX_RT_FRAMEWORK_ROOT``, respectively.
Replace the default paths in commands if you chose another workspace location.

Python Environment
------------------

Each workspace has its own Python environment, ``.venv``; downloads and
mirrors can be shared. `Workspace Design`__ explains the separation
between installed dependencies and shell activation.

.. warning::

   Do not initialize with ``--symlink``, which also shares the Python
   environment. A shared environment lets installation in one workspace
   change the Python tools used by another.

`Workspace Troubleshooting`_ covers recovery from an unintentionally shared
Python environment.

Environment Files
-----------------

`Activate the Workspace`_ describes how activation uses these files.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - File
     - Purpose
   * - ``dxrt-env.sh``
     - Active workspace and toolchain paths, written by the ``env-vars``
       install step (``make install-env-vars``); do not edit by hand.
   * - ``dxrt-env.d/*.sh``
     - Generated extension layers, loaded after the base file in lexical
       filename order. See `Environment Precedence`_ for precedence.
   * - ``dxrt-envcleanup.sh``
     - Generated variable ownership and required-layer inventory, used by
       activation and ``dxrt_envcleanup``.
   * - ``dxrt-setup.sh``
     - Copied from the target; loads the selected workspace environment when
       sourced. See `Activate the Workspace`_.

`Environment Variables`_ describes the framework and workspace variables,
including the extension variables ``DXRT_EXTRA_PATH`` and
``DXRT_EXTRA_LD_LIBRARY_PATH``. ``DXRT_WEST_MANIFEST_FILE`` is a manifest
variable of the workspace ``Makefile``, not an environment variable; see
`Manifest Variables`_.

Related
-------

* `Workspace Commands`_: the Make commands that use these files.
* `Activate the Workspace`_: how activation loads the environment files.
* `Workspace Design`_: how the files and directories fit together.

.. source-link-targets

__ workspace-design.rst
__ workspace-design.rst
.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim
.. _Workspace Design: workspace-design.rst
.. _Workspace Commands: workspace-commands.rst
.. _Activate the Workspace: activate-workspace.rst
.. _Environment Variables: ../../../doc/reference/environment-variables.rst
.. _Environment Precedence: workspace-design.rst#environment-precedence
.. _Manifest Variables: workspace-commands.rst#manifest-variables
.. _Workspace Troubleshooting: troubleshooting.rst#the-python-environment-is-shared-between-workspaces
