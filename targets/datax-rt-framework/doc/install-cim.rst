.. doc-type: how-to; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-install:

Install or Update CIM
=====================

.. description::

   Install or update Code in Motion on Linux, WSL, or macOS.

Install `Code in Motion (CIM)`_, the tool used to provision the
development workspace, or update an existing installation. These steps apply
to Linux, WSL, and macOS.
For other platforms, system-wide installation, or building from source, see
the `upstream CIM installation instructions`_.

Prerequisites
-------------

* ``curl`` and ``tar``.

Install CIM
-----------

Run the upstream install script to install the latest release:

.. shell:: sh

   $curl -fsSL https://analogdevicesinc.github.io/cim/install.sh | sh

The script installs ``cim`` into ``~/.local/bin``. If that directory is not on
your ``PATH``, add it to your shell profile:

.. tab-set::

   .. tab-item:: Bash

      .. shell:: bash

         $echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.bashrc
         $source ~/.bashrc

   .. tab-item:: Zsh

      .. shell:: zsh

         $echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.zshrc
         $source ~/.zshrc

Verify the Installation
-----------------------

Check that the current shell can find CIM:

.. shell::

   $cim --version

The command prints the installed version. Check it against
`Workspace Prerequisites`_ before creating a workspace.

Update CIM
----------

Use the CLI to update an installed version:

.. shell::

   $cim utils update

Run ``cim --version`` again to verify the installed version. Updating CIM
does not by itself refresh an existing workspace's dependencies.

Next Steps
----------

* Create a workspace and run an example with the `Quick Start`_.
* Check the remaining requirements in `Workspace Prerequisites`_.

.. source-link-targets

.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim
.. _upstream CIM installation instructions: https://github.com/analogdevicesinc/cim#installation

.. _quick start: quick-start.rst

.. _workspace prerequisites: prerequisites.rst
