.. doc-type: landing; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _index:

DataX-RT Framework Documentation
================================

.. description::

   Start here to build, run, and extend signal chains with the DataX-RT
   framework, or to look up how it works.

.. include:: ../README.rst
   :start-after: .. prerelease-notice-start
   :end-before: .. prerelease-notice-end

Welcome to the Analog Devices, Inc. (ADI), DataX-RT Framework documentation.

.. include:: ../README.rst
   :start-after: .. about-start
   :end-before: .. about-end

Start Here
----------

New to the framework? Follow the :ref:`cim-quick-start`; it creates a
workspace and runs an example that needs no hardware. The recommended
workflow installs and runs :cim:`Code in Motion (CIM) <#>` directly on your
host system. Docker is not required.

Which Guide Do I Use?
---------------------

Pick the section that matches what you need right now. Each row links to the
best first page; the section overviews list everything else.

.. list-table::
   :widths: 40 60
   :header-rows: 1

   * - I want to ...
     - Start here
   * - Set up a workspace and run a first example, with no hardware
     - :ref:`cim-quick-start` (Tutorials)
   * - Learn by building something specific
     - :ref:`Examples and Demos <documentation-examples>` (Tutorials)
   * - Install, activate, or repair a workspace
     - :doc:`user-guide/workspace/index` (User Guides)
   * - Build and run an application from a signal chain
     - :doc:`user-guide/build-and-run` (User Guides)
   * - Plug in an existing C/C++ or Simulink-generated algorithm
     - :doc:`user-guide/external-algorithm` (User Guides)
   * - Control chains, parameters, and taps from the Zephyr shell
     - :doc:`user-guide/pipeline-shell` (User Guides)
   * - Diagnose a workspace that fails to install or activate
     - :ref:`cim-troubleshooting` (User Guides)
   * - Enable logging or profile an application
     - :doc:`user-guide/configure-logging`, :doc:`user-guide/profile-an-application`
       (User Guides)
   * - Write a new processing node
     - :doc:`examples/custom-node` (Tutorials)
   * - Write a node that works on several sample types
     - :doc:`developer-guide/adding-nodes` (Developer Guides)
   * - Add a package that extends the framework
     - :ref:`package-developer-guide` (Developer Guides)
   * - Add a SoC target to the framework or to a package
     - :ref:`how-to-targets` (Developer Guides)
   * - Contribute to the framework or the documentation
     - :doc:`developer-guide/contributing` (Developer Guides)
   * - Understand how the pipeline, threading, and targets work
     - :ref:`Explanation <documentation-architecture>`
   * - Look up a CLI command, YAML key, environment variable, or API
     - :ref:`Reference <reference-section>`
   * - Look up the meaning of a term
     - :doc:`reference/glossary` (Reference)
   * - See what changed in a release
     - :doc:`releases/release-notes`
   * - Check the license of the framework
     - :doc:`releases/license`

.. tip::

   Unsure where to start? Follow the quadrant that matches your intent:
   *learning* goes to Tutorials, *a task* to User or Developer Guides,
   *understanding* to Explanation, and *a fact to look up* to Reference.

Documentation Sections
----------------------

.. grid::
   :columns: 2

   .. card:: Tutorials
      :ref: documentation-examples

      Learn by doing: run the Quick Start, then follow guided examples and
      demos.

   .. card:: User Guides
      :ref: how-to

      Complete a task, such as activating a workspace, generating an
      application from YAML, or integrating an external algorithm.

   .. card:: Developer Guides
      :ref: documentation-developer-guide

      Change the framework, add packages and targets, and contribute
      documentation.

   .. card:: Explanation
      :ref: documentation-architecture

      Understand how the framework and the workspace work, and why.

   .. card:: Reference
      :ref: reference-section

      Look up C++ API, CLI, YAML, workspace, and build details.

   .. card:: Releases

      Read the release notes for each published version and the license.

.. toctree::
   :caption: Tutorials
   :maxdepth: 1
   :titlesonly:
   :hidden:

   examples/quick-start
   examples/index

.. toctree::
   :caption: User Guides
   :maxdepth: 1
   :titlesonly:
   :hidden:

   Workspace <user-guide/workspace/index>
   Applications <user-guide/build-and-run>
   Runtime <user-guide/diagnostics>

.. toctree::
   :caption: Developer Guides
   :maxdepth: 1
   :titlesonly:
   :hidden:

   Targets and Toolchains <developer-guide/targets/index>
   Packages and Modules <developer-guide/packages-and-modules/index>
   Contributing <developer-guide/contributing>

.. toctree::
   :caption: Explanation
   :maxdepth: 1
   :titlesonly:
   :hidden:

   Workspace <explanation/workspace-design>
   Applications <explanation/codegen>
   Runtime <explanation/runtime>
   Targets and Toolchains <explanation/targets-and-toolchains>
   Contributing <explanation/contributing>

.. toctree::
   :caption: Reference
   :maxdepth: 1
   :titlesonly:
   :hidden:

   C++ API <api/index>
   Component Catalog <autogen/components/index>
   Workspace <reference/workspace/index>
   Applications <reference/cli-and-formats>
   Runtime <reference/runtime>
   Targets and Toolchains <reference/target-descriptors/index>
   Packages and Modules <reference/package-descriptors/index>
   Contributing <reference/contributing>
   reference/glossary

.. dxrt-packages-toctree

.. toctree::
   :caption: Releases
   :maxdepth: 1
   :titlesonly:
   :hidden:

   Release Notes <releases/release-notes>
   License <releases/license>

.. internal-docs-start

.. toctree::
   :caption: Internal
   :maxdepth: 1
   :titlesonly:
   :hidden:

   internal/index

.. internal-docs-end

.. include:: ../README.rst
   :start-after: .. license-start
   :end-before: .. license-end

.. |license| replace:: :dxrt-source-file:`BSD 3-Clause License <LICENSE.rst>`
