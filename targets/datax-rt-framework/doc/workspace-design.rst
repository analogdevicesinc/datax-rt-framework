.. doc-type: explanation; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _cim-workspace-design:

Workspace Design
================

.. description::

   Why DataX-RT development uses a managed workspace, and how CIM, west, and
   shell activation divide the work.

The recommended environment for DataX-RT development is a workspace managed
by Code in Motion (CIM). Its definition is the
``datax-rt-framework`` target manifest, ``sdk.yml``, which brings the framework
checkout, toolchains, Python tools, and platform dependencies together under
one workspace root.

The workspace supplies the environment around the source code; the framework
and its examples retain their own build logic. Application developers and
framework contributors therefore share the same environment model, whether
they use the default framework clone or a separately maintained local
checkout.

Why Use a Managed Workspace?
----------------------------

A framework checkout contains source code, not a complete development
environment. Embedded examples also need SDKs and platform sources, while
the CLI and supporting tools need a Python environment. When developers
assemble these independently, differences in tool versions and paths can
make the same source behave differently on different machines.

The target manifest records toolchain versions and provisioning steps.
The framework's west manifest records Zephyr dependency revisions. Together,
these make the environment's inputs explicit and reduce dependence on
host-installed tools. This is a shared baseline, not a frozen development
image: source changes and personal environment overrides remain possible.

The Workspace Model
-------------------

.. mermaid::

   flowchart LR
       accTitle: Development workspace responsibilities
       accDescr {
           The target manifest defines the environment and the workspace
           entry points. Activation exposes the environment to tools, while
           the framework checkout supplies build logic.
       }
       M["Target manifest"] -->|"defines"| E["Tools and<br/>dependencies"]
       M -->|"generates"| K["Workspace<br/>Makefile"]
       E -->|"selected by<br/>activation"| S["Shell<br/>environment"]
       K -->|"delegates to"| F["Framework and example<br/>build logic"]
       S -->|"inherited by"| B["Build tools"]
       F -->|"configures"| B
       style M fill:#FFE4B5,stroke:#333,color:#000
       style E fill:#90EE90,stroke:#333,color:#000
       style K fill:#90EE90,stroke:#333,color:#000
       style F fill:#90EE90,stroke:#333,color:#000
       style S fill:#DDA0DD,stroke:#333,color:#000
       style B fill:#DDA0DD,stroke:#333,color:#000

The manifest describes what surrounds the source checkout. The generated
workspace ``Makefile`` provides entry points into that checkout, and
activation makes the provisioned tools available to the shell. These are
separate responsibilities: installing tools, selecting an environment, and
building an application are not the same operation.

Dependency Management Boundaries
--------------------------------

Dependency management is divided between CIM and west. CIM provisions
the outer workspace, including toolchains, the Python environment, and, by
default, the framework checkout. west manages the nested Zephyr workspace in
``zephyr-ws/`` using the framework's ``zephyr/west.yml`` manifest.

This keeps Zephyr's module relationships in west's native manifest rather
than duplicating them in the CIM target. The framework checkout is west's
manifest repository, so the Zephyr revisions follow the manifest in the
selected framework source.

Within provisioning, SDK dependencies are prepared before project setup.
The dependencies supply tools and platform sources; project setup connects
the selected checkout to that environment by installing its CLI, shell
completion, and YAML schemas. The environment can therefore support a
developer-provided checkout as well as CIM's default framework clone.

Installation and Activation Are Separate
-----------------------------------------

Provisioning creates files and installs dependencies on disk. Activation
selects those dependencies for a particular shell by loading paths and
environment variables. Keeping these separate allows an existing workspace
to be used from a new terminal without repeating installation.

``dxrt-setup.sh`` changes the calling shell's environment, so activation is
local to that shell and inherited by the tools it launches. Activation removes
the previous workspace's generated variables and added paths before loading
the selected workspace. Switching environments changes which tools a shell
uses, not which workspaces are installed on disk.

.. _cim-workspace-scripts:

Maintained Scripts and Generated Configuration
**********************************************

Activation behavior and workspace settings have different lifetimes.
``dxrt-setup.sh`` is maintained in the target and copied into the workspace.
The environment files, ``dxrt-env.sh`` and ``dxrt-env.d/*.sh``, and the cleanup
script, ``dxrt-envcleanup.sh``, are generated from workspace configuration.
They can be regenerated as that configuration changes, which is why personal
settings belong outside them.

.. _cim-environment-layers:

Environment Precedence
**********************

Activation loads defaults from ``dxrt-env.sh``, extension defaults from
``dxrt-env.d/*.sh`` in filename order, then user overrides from
``${XDG_CONFIG_HOME:-$HOME/.config}/datax-rt/config``. This order separates
base workspace settings, target-specific additions, and personal choices.
Later layers can override earlier settings. Personal choices therefore do
not require changes to the shared manifest or generated configuration.

The layers are read on each activation, not only during installation.
An already active shell retains its environment until it is refreshed;
changing a configuration file does not change running shells.
`Activate the Workspace`_ covers the corresponding operations.

The Workspace Supports the Build System
----------------------------------------

The workspace ``Makefile`` is an entry point, not a second implementation of
each example's build. It dispatches through ``datax-rt-framework.mk`` to the
selected example's ``cim.mk``, which integrates with its CMake build.

These Make files remain in the framework checkout and are read when workspace
commands run. Build behavior therefore follows the source being developed
rather than a copied implementation in the generated workspace. Directly
invoked tools, such as CMake, west, and the CLI, inherit the same activated
environment; the workspace entry points do not require a separate tool setup.

Shared Foundations and Target Extensions
----------------------------------------

Specialized environments often need additional tools or defaults,
but still rely on the same framework and build integration. CIM's
``extends:`` and ``overlay:`` mechanisms let their targets build on the base
manifest rather than maintain independent copies of it.

Extensions preserve the same division of responsibility: manifests describe
the environment, and the framework and examples supply build logic.
Target-specific environment layers add settings without replacing the shared
activation script.

Package Visibility and Build Dependencies
----------------------------------------------

Workspace Make uses explicit package roots to determine which packages can
contribute commands and examples. This makes its command set depend on the
workspace's configured roots, rather than every package that CMake might
discover through registries or fallback locations.

Visibility and dependency selection are separate. A visible package can
offer examples without becoming a dependency of every application; each
example declares the packages its build requires. This keeps the workspace's
available commands broader than any one application's dependency set.

A personal package path belongs in user configuration when only one
developer needs it. Target environment layers express shared package choices
for a team or product. Both feed activation, but only the latter form part of
the shared workspace definition.

Related
-------

* `Quick Start`_: create a workspace and run an example.
* `Activate the Workspace`_: activate and refresh the environment.
* `Workspace Prerequisites`_, `Workspace Layout`_, and `Workspace Commands`_:
  workspace reference.
* `Package Discovery`_ and the `Build Lifecycle`_: how the build finds
  packages and resolves the target.

.. source-link-targets

.. _activate the workspace: activate-workspace.rst

.. _build lifecycle: ../../../doc/reference/cmake-integration.rst

.. _package discovery: ../../../doc/reference/package-descriptors/package-discovery.rst

.. _quick start: quick-start.rst

.. _workspace commands: workspace-commands.rst

.. _workspace layout: workspace-layout.rst

.. _workspace prerequisites: prerequisites.rst
