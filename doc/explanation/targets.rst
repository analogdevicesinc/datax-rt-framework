.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _about-targets:

About Targets
=============

.. description::

   What a target identifier stands for, why its segments differ in order from
   the directories, and whether a target belongs in the framework or a package.

Every build, signal-chain validation and code generation run starts from one
target identifier. A build reads it from ``DXRT_TARGET``, and the other two
read it from the ``target:`` string in the signal-chain YAML. This page
explains what that identifier stands for, why its segments appear in a
different order than the directories that hold the files, and whether your
own target belongs in the framework or in a package. It does not list files
or give steps; the links in each section lead there.

Context
-------

The framework runs the same pipeline on a Linux machine, on Zephyr and on
bare metal. Each of those runs on some hardware, and the hardware decides
which compiler builds the code, which flags it needs, which flash tool loads
it and which processor core runs which part of the pipeline. The framework
keeps that knowledge out of the node code. It collects it in one place per
piece of hardware and calls that place a :term:`target`.

What a Target Is
----------------

A target is the framework's description of one place your application
runs: one processor core, or :term:`subsystem`, of one :term:`SoC` on one
:term:`board`. The build machine itself is also a target, so a pipeline can
run on your workstation with no board attached.

You name a target with the :envvar:`DXRT_TARGET` identifier. A target is more
than a name: the framework keeps a directory of descriptors, build files and
flash commands for it, which :ref:`target-directory` describes. The accepted
identifier forms are in :ref:`soc-yaml-target-identifier`.

Identifier Order and Directory Nesting
--------------------------------------

The identifier reads from the most specific part to the most general one:
board, SoC, subsystem. The directories nest the other way round: the
:term:`family`, then the SoC, then the board. The two orders differ because
they answer different questions.

The identifier answers what you want to run on. You know your board and the
core you target, so you write ``acme_evk/acme100/m0``. The directories answer
what belongs together. A SoC owns its architecture and toolchain, and all of
its boards share them, so the board directory sits inside the SoC directory
and the SoC sits inside its family.

.. mermaid::

   flowchart LR
      subgraph Ident["Identifier segments"]
         B["board<br/>acme_evk"]
         S["SoC<br/>acme100"]
         M["subsystem<br/>m0"]
      end

      subgraph Dirs["Directories, general to specific"]
         F["family<br/>acme/"]
         D["SoC directory<br/>acme100/"]
         Y["soc.yaml"]
         BD["board.yaml, board files<br/>acme_evk/"]
         F --> D
         D --> BD
         D --> Y
      end

      B --> BD
      S --> D
      M -.-> Y

      style B fill:#FFE4B5,stroke:#333,color:#000
      style S fill:#FFE4B5,stroke:#333,color:#000
      style M fill:#FFE4B5,stroke:#333,color:#000
      style D fill:#90EE90,stroke:#333,color:#000
      style BD fill:#DDA0DD,stroke:#333,color:#000

The identifier segments on the left each lead to one place on the right: the
board to its board directory, the SoC to its directory, and the subsystem to an
entry in ``soc.yaml``.

The middle segment is the one the framework searches for. It matches the
name of the directory that holds ``soc.yaml``, wherever that directory sits.
The identifier never names a family or a package, so the SoC name alone
leads to the files. :doc:`target-resolution` explains that design choice; the
exact search scope and ambiguity rules are listed in
:doc:`../reference/target-descriptors/target-resolution`.
A board is a directory with a ``board.yaml`` that lists the subsystems it
supports, so adding a board for an existing SoC means adding one directory.
The Zephyr board is the board segment itself, so a board name cannot drift
from the identifier.

Choosing a Home
---------------

You can place a target in two homes. In the framework, the files live under
:file:`lib/target/{family}/{soc}/`. In a :term:`package`, they live under
:file:`{package}/targets/{soc}/`, and the search covers that directory as one
more :term:`target root`. The identifier looks the same in both cases, and so
does the directory content. The difference lies in who owns the files and in
what each home can do.

.. list-table::
   :widths: 28 36 36
   :header-rows: 1

   * - Question
     - Framework
     - Package
   * - Where do the files live?
     - In the framework repository.
     - In your package.
   * - What does it ship and get reviewed with?
     - The framework release and its review.
     - The package, on its own schedule.
   * - Can a new :term:`toolchain variant` be selected by name?
     - Yes. The framework owns the variant directory.
     - No. The target passes the toolchain file itself.
   * - How does it get Kconfig?
     - Through the framework's single Zephyr module entry.
     - Through the package's own Zephyr module.

Choose the framework when the target is meant for everyone who uses the
framework. A framework target ships and is reviewed with the framework, so
its release schedule is the framework's. It can also use everything the
framework provides, such as a new toolchain variant that becomes selectable
by name.

Choose a package when the target belongs to a product, a vendor or a team.
The package ships and is reviewed on its own schedule, and removing it needs
no change to the framework. A package that owns the SoC directory is selected
automatically when you use that SoC. Keep in mind three limits:

* SoC names are global across the framework and every discovered package, so
  two packages cannot both provide one; see :doc:`target-resolution`.
* A package cannot add a variant that the framework selects for you, because
  the toolchain root belongs to the framework; see :ref:`toolchains-selection`.
* A package target that needs Kconfig ships its own Zephyr module, because the
  framework's module has one Kconfig entry; see
  :ref:`package-layout-zephyr-module`.

Workspace Targets Are Different
-------------------------------

The repository-root ``targets/`` directory holds workspace manifests that
``cim init --target`` reads to set up a development environment. They have
nothing to do with ``DXRT_TARGET``. The glossary entry for
:term:`workspace target` keeps the two meanings apart.

Related
-------

* :ref:`target-directory`: the files in a SoC and a board directory and
  what each does.
* :ref:`soc-yaml`: the descriptor format.
* :doc:`target-resolution`: why SoC names are global and how the resolver
  fits into package selection.
* :doc:`../reference/target-descriptors/target-resolution`:
  exact lookup, package selection, and derived build inputs.
* :ref:`about-targets-compatibility`
* :ref:`about-targets-toolchains`
* :ref:`reference-toolchains`: the toolchain variants and how the build
  selects one.
* :ref:`add-a-toolchain-variant`: add a variant to the framework.
* :ref:`manage-module-compatibility`: exclude or restrict modules for a
  target.
* :ref:`how-to-targets`: add a target in the framework or in a package.
* :ref:`tutorial-first-target`: build a first target step by step.
* :doc:`/reference/glossary`: short definitions of the build and target
  terms.
