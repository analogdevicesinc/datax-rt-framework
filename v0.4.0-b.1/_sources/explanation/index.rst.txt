.. doc-type: landing; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

:orphan:

.. _documentation-architecture:

Explanation
===========

.. description::

   Understand why DataX-RT Framework is designed the way it is: the workspace,
   code generation, the runtime model, targets and toolchains, and the build.

This section is for application developers, integrators, and contributors who
want to know how DataX-RT Framework works and why it is designed this way: the
workspace, code generation, the runtime model and its portability layer,
targets and toolchains, and the source and build organization. It does not
hold step-by-step tasks, which are in
the :ref:`User Guides <how-to>` and the :ref:`Developer Guides
<documentation-developer-guide>`, or lookup material, which is in the
:ref:`reference-section`.

DataX-RT Framework runs a processing pipeline, a set of chains of nodes, on one
or more hosts, and the same pipeline definition runs on Linux, Zephyr, and
bare-metal targets. Start with :doc:`pipeline-architecture` for the model and
its diagram; the :doc:`glossary </reference/glossary>` defines the terms. The
design follows five principles, each explained on the page named here:

* **Modularity**: self-contained, loosely coupled nodes registered at build
  time (:doc:`repository-layout`, :doc:`build-system`).
* **Portability**: one codebase across POSIX, Zephyr, and bare metal
  (:doc:`platform-abstraction`).
* **Distribution**: one chain can span several hosts
  (:doc:`pipeline-architecture`, :doc:`composite`).
* **Real-time determinism**: processing is decoupled from the threading
  strategy (:doc:`threading`).
* **Zero external dependencies**: no ``std::``, only ATL primitives
  (:doc:`atl`).

Workspace
---------

* :doc:`workspace-design`: how the :cim:`CIM <#>` workspace divides the
  work between CIM and west, and why it is built the way it is.

Applications
------------

* :doc:`codegen`: how the Codegen CLI turns signal-chain YAML into a
  buildable application.

Runtime
-------

Read these in order: the core model first, then the distributed runtime. The
group page is :doc:`runtime`.

* :doc:`signal-chain`: the core model of nodes, buffers, and parameters, and
  how data moves through a single chain.
* :doc:`pipeline-architecture`: the distributed pipeline, chain, and segment
  model, and how data crosses segment boundaries.
* :doc:`composite`: the message router, which fans one host's traffic across
  multiple child links and relays multi-hop messages.
* :doc:`threading`: who owns which state, how control requests are queued while
  data stays direct, and when requests take effect.
* :doc:`platform-abstraction`: how one codebase runs portably across POSIX,
  Zephyr, and bare-metal targets.

Targets and Toolchains
----------------------

The group page is :doc:`targets-and-toolchains`.

* :doc:`targets`: what a target is, why the identifier order differs from the
  directory nesting, and whether a target belongs in the framework or in a
  package.
* :doc:`target-resolution`: how ``DXRT_TARGET`` becomes a SoC directory, an
  owning package, and the build inputs derived from them.
* :doc:`compatibility-rules`: compatibility rules let a target say which
  modules it does not build, so one source tree serves all targets.
* :doc:`toolchains`: a target does not ship a compiler. It names the
  toolchain it needs, and the framework configures that toolchain from the
  target.

Contributing
------------

The group page is :doc:`contributing`.

* :doc:`atl`: why framework code uses ``atl::`` types instead of ``std::``.
* :doc:`build-system`: why modules are CMake targets and why configuring comes
  before ``project()``.
* :doc:`repository-layout`: how the source tree is organized and where node,
  platform, and target code belongs.
* :doc:`template-nodes`: why nodes over several sample types are header-only
  templates.
* :doc:`documentation-model`: why the documentation separates learning, tasks,
  lookup, and design discussion.
