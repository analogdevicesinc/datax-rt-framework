.. doc-type: reference; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-prerequisites:

Workspace Prerequisites
=======================

Host requirements for creating the DataX-RT Framework workspace with
`Code in Motion (CIM)`_, for application developers and integrators.
The host tools listed below are prerequisites for workspace creation.
The manifest provisions the toolchains and Python environment separately.

Supported Hosts
---------------

.. list-table::
   :align: center
   :header-rows: 1
   :widths: 30 35 35

   * - Operating system
     - Architecture
     - Notes
   * - Linux
     - ``x86_64``, ``arm64``
     - Ubuntu 22.04, 24.04, or 26.04, or Debian 13.
   * - macOS
     - ``x86_64``, ``arm64``
     - Apple Silicon or Intel, with Homebrew. No Zephyr SDK exists for Intel,
       so Zephyr examples are unavailable there.
   * - Windows
     - ``x86_64``
     - Through `WSL2`_.

On Linux and Apple Silicon macOS, the workspace provisions LLVM and the
Alif APSS target sysroot for the A32 Linux build of ``e8_linux_chain``.
Root filesystem repacking with ``cramfs-tools`` remains Linux-only.

Required Host Tools
-------------------

.. list-table::
   :align: center
   :header-rows: 1
   :widths: 30 70

   * - Tool
     - Notes
   * - ``cim``
     - Version 1.2.7 (tested) or newer, on ``PATH``. See `Install CIM`_.
   * - ``curl`` and ``tar``
     - Needed by the CIM install script.
   * - ``git``
     - Clones the framework and the other repositories of a workspace.
       Configure credentials for any repository that requires them; never put
       credentials in ``sdk.yml``.
   * - GNU make 4.2 or newer
     - Needed by the generated workspace Makefile. On macOS, install it with
       ``brew install make`` and put
       ``$(brew --prefix make)/libexec/gnubin`` first on ``PATH``.
   * - ``sudo``
     - Needed once per machine, when ``cim init --full`` or
       ``cim install os-deps`` installs the host packages.

Related
-------

* `Install CIM`_: install or update the provisioning tool.
* `Quick Start`_: create a workspace on a supported host.
* `Workspace Layout`_: what the workspace contains once created.

.. _WSL2: https://learn.microsoft.com/windows/wsl/install

.. source-link-targets

.. _Code in Motion (CIM): https://github.com/analogdevicesinc/cim
.. _Install CIM: install-cim.rst
.. _Quick Start: quick-start.rst
.. _Workspace Layout: workspace-layout.rst
