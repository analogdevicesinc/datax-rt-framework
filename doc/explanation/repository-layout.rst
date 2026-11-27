.. doc-type: explanation; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _repository-layout:

Repository Layout
=================

.. description::

   Why the source tree is organized by increasing hardware specificity, and
   the rule that decides where a node or target file belongs.

Where does a new file belong in the source tree, and why is the tree organized
that way? This page explains how framework and :term:`package` source files are
organized and how the layout relates to :term:`target` selection. The CMake
inputs, lifecycle and target names that build the tree are in
:doc:`../reference/cmake-integration`.

Directory Structure
-------------------

.. code-block:: text

   lib/
   ├── atl/                     # Embedded standard library implementations
   ├── core/                    # Framework primitives (always included)
   │   ├── noos/                # Bare-metal (no-OS) implementations
   │   ├── posix/               # POSIX-specific implementations
   │   └── zephyr/              # Zephyr-specific implementations
   ├── modules/                 # Node implementations
   │   ├── <node>.hpp           # Platform-agnostic nodes
   │   ├── <node>.cpp
   │   ├── bm/                  # BM-specific nodes
   │   ├── iio/                 # IIO integration nodes
   │   │   └── zephyr/
   │   ├── posix/               # POSIX-specific nodes
   │   ├── profiling/           # Profiling support
   │   └── zephyr/              # Zephyr-specific nodes
   │       └── dts/bindings/
   ├── platforms/               # Platform abstraction layers
   │   ├── bm/
   │   ├── noos/
   │   ├── posix/
   │   └── zephyr/
   └── target/                  # Target configuration
      └── <family>/             # Family of SoCs
         ├── compatibility.yaml # Family compatibility rules
         └── <soc>/             # soc.yaml, compatibility.yaml, SoC sources
            └── <board>/        # Board files and sources

Hardware-specific code can also ship as a source package under
``packages/<name>/``, with its own ``modules/``, ``targets/``, ``examples/``,
``tests/``, and ``doc/`` directories. See :ref:`package-documentation`.

A package's SoC directories may sit at any depth under ``targets/``; see
:ref:`soc-yaml-soc-directory` for how the SoC and its family are identified.


Node Categories
---------------

.. list-table::
   :header-rows: 1
   :widths: 25 45 30

   * - Category
     - Description
     - Location
   * - Generic
     - No platform or core dependencies
     - ``lib/modules/``
   * - Platform-Specific
     - Same interface, platform-dependent implementation
     - ``lib/modules/<platform>/``
   * - Target-Specific
     - Configuration and sources tied to one SoC or board
     - ``lib/target/<family>/<soc>/``,
       ``lib/target/<family>/<soc>/<board>/``


Design Rationale
----------------

The repository uses a **module-centric layout** organized by **increasing
hardware specificity** (generic → platform → target). Key properties:

- **Organic Growth**: Directories exist only when there's code. No scaffolding
  required.

- **Module-First Organization**: Related implementations are grouped together.
  Platform variants live as siblings within ``lib/modules/`` rather than
  scattered across the tree.

- **Predictable Placement**: Consistent rules determine where code belongs:

   .. mermaid::

      flowchart LR
         Start[Where does this node belong?]

         Start --> Q1{Runs on all targets and cores?}
         Q1 -->|Yes| Q2{Uses platform-specific API calls?}
         Q2 -->|No| Generic[lib/modules/&lt;node&gt;]
         Q2 -->|Yes| Platform[lib/modules/&lt;platform&gt;/&lt;node&gt;]

         Q1 -->|No| Q3{Specific to one board?}
         Q3 -->|No| TargetSoc[lib/target/&lt;family&gt;/&lt;soc&gt;/]
         Q3 -->|Yes| Board
         Board["lib/target/&lt;family&gt;/<br/>&lt;soc&gt;/&lt;board&gt;/"]

         style Start fill:#FFE4B5,stroke:#333,color:#000
         style Q1 fill:#FFE4B5,stroke:#333,color:#000
         style Q2 fill:#FFE4B5,stroke:#333,color:#000
         style Q3 fill:#FFE4B5,stroke:#333,color:#000
         style Generic fill:#90EE90,stroke:#333,color:#000
         style Platform fill:#87CEEB,stroke:#333,color:#000
         style TargetSoc fill:#DDA0DD,stroke:#333,color:#000
         style Board fill:#DDA0DD,stroke:#333,color:#000

- **Shallow Nesting**: Maximum depth of 4-5 levels.

- **Incremental Evolution**: Adding platform support means adding files, not
  restructuring.


Build Integration
-----------------

The layout feeds the build in two ways. ``DXRT_TARGET`` and ``DXRT_PLATFORM``
choose the target directory and the platform directory that the build
configures, and each module under ``lib/modules/`` is registered as a CMake
target named ``<namespace>::<name>``, such as ``dxrt::gain``. The variables,
the host-target rules, the configure lifecycle and the target-naming table are
in :doc:`../reference/cmake-integration`; the reasoning behind the lifecycle is
in :doc:`build-system`.

Related
-------

* :doc:`../reference/cmake-integration`: build variables, host targets,
  build lifecycle and target naming.
* :doc:`build-system`: why modules are registered as CMake targets and why
  the lifecycle is ordered as it is.
* :doc:`atl`: the framework utility types used in the sources.
* :doc:`platform-abstraction`: how platform-specific primitives are
  selected.
* :doc:`targets`: what a target is and where it belongs.
