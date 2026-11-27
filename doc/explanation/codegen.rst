.. doc-type: explanation; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _about-codegen:

How the Codegen CLI Works
=========================

.. description::

   Why the Codegen CLI generates applications from signal-chain YAML, what
   its pipeline does, and how the generated tree joins the workspace build.

The Codegen CLI (the ``datax-rt`` command) turns a :term:`signal chain` YAML
file into a buildable application. You describe nodes, links, and targets in
YAML. The tool writes the C++ wiring and the build files, so the application
has no hand-written wiring to keep in step with the chain.

Pipeline
--------

The command works in three stages:

#. **Load and validate.** It reads the YAML, checks it against the schema,
   and runs a fixed list of passes over the model. The passes inject
   component and chain-level parameter defaults, fill in the default
   target, resolve ``external`` node paths, check that every node ID is a
   known component, validate parameters, check the topology and the data
   types between links, and resolve IIO settings. A failing pass stops the
   pipeline.
#. **Resolve.** It maps each node to a component descriptor and each
   target string to a :term:`target`. ``chain validate`` stops before
   this step for the target string, so it accepts an unknown target.
   ``chain generate`` rejects it only for a chain with links between
   targets, because link resolution parses the target. A single-target
   chain with an unknown target generates, and the CMake configure fails
   later.
#. **Render.** It fills Jinja2 templates and writes the files.

.. mermaid::

   flowchart LR
     Y[signal_chain.yaml] --> V[Load and validate]
     V --> R[Resolve components and targets]
     R --> T[Render templates]
     T --> A[apps/name/]

Generated Tree
--------------

The output is ``apps/<name>/``. It holds ``cim.mk``, ``host_config.hpp``, and
one ``<name>_<target-id>/`` project per out-of-process target. Each project
has a ``CMakeLists.txt`` and ``src/main.cpp``. A Zephyr project also has
``prj.conf`` and a ``boards/`` directory copied from the target.

There is one project per out-of-process target because each one is a
separate program, with its own toolchain, image, and flash step. A host and
a board cannot share one CMake build. In-process targets run inside the
program of their parent, so they share its project. A build adds
``apps/<name>/build/<name>_<id>/``.

How cim.mk Joins the Workspace Build
------------------------------------

The framework make file includes ``apps/*/cim.mk`` next to the example
``cim.mk`` files, relative to the make working directory. For that reason,
``make`` must run from the workspace root. ``cim.mk`` defines the make
targets of the application: build, flash, run, and clean, for the whole app
and for each target. The list is in :ref:`cim-workspace-commands`.

Discovery
---------

The tool finds components and targets in the framework tree and in the
packages under ``<framework>/packages``. It also searches the directories of
:envvar:`DXRT_EXTRA_MODULES` for components and the directories of
:envvar:`DXRT_EXTRA_TARGETS` for target descriptors. The order and the rules
are in :ref:`package-discovery-cli`.

Regeneration and Custom Code
----------------------------

``chain generate`` overwrites the generated files without a prompt. It
keeps ``build/`` and files it did not write. Edits to generated files are
therefore lost on the next run.

Put custom logic in a module, not in the generated tree. A module is a
node with a component descriptor, and the generator wires it in like any
other. To write one, see :ref:`add-a-module`.

Where to Go Next
----------------

* :ref:`cli-guide`: generate and build an app, step by step.
* :doc:`Codegen CLI Reference <../reference/cli-reference>`: commands and
  options.
* :doc:`Signal Chain YAML Syntax <../reference/signal-chain-yaml-syntax>`
  and :doc:`Component YAML Syntax <../reference/component-yaml-syntax>`:
  the input formats.
