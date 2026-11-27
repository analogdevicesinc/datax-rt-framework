.. doc-type: reference; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-glossary:

Glossary
========

.. description::

   Definitions of the runtime, target, and build terms of DataX-RT, each with
   a link to the page that holds the full rules.

This page defines the terms of the framework for application developers,
integrators, and contributors. Each entry is short and links to the page that
holds the full rules.

.. glossary::

   target
      One :term:`subsystem` of one :term:`SoC` on one :term:`board`, or the
      build machine itself; selected with :envvar:`DXRT_TARGET`. See
      :ref:`soc-yaml-target-identifier`.

   target identifier
      The value of :envvar:`DXRT_TARGET`, in the form
      ``board/soc/subsystem``, ``host``, or ``host/<arch>``, such as
      ``acme_evk/acme100/m0``. The directory nesting differs from this order.
      Also called the target string.
      See :ref:`soc-yaml-target-identifier`.

   SoC
      The system on chip that a :term:`target` runs on. A directory that
      holds a ``soc.yaml`` defines it, and the directory name is the SoC name.
      See :ref:`soc-yaml-soc-directory`.

   family
      The directory level that groups related :term:`SoCs <SoC>` under a
      :term:`target root`, such as ``lib/target/<family>/<soc>``. The family
      is not part of the :term:`target identifier`. See
      :ref:`soc-yaml-soc-directory`.

   board
      The hardware that carries the :term:`SoC`, and the first segment of the
      :term:`target identifier`. Its directory sits inside the SoC directory
      and holds the board files. See :ref:`target-directory`.

   subsystem
      A processor or core of a :term:`SoC` that runs its own build, such as
      ``m0``, and the last segment of the :term:`target identifier`. The
      ``soc.yaml`` of the SoC declares the subsystems. See
      :ref:`soc-yaml`.

   platform
      The kind of software environment a build targets: ``posix``,
      ``zephyr``, ``bm``, or ``noos``. It is set with
      :envvar:`DXRT_PLATFORM`.

   toolchain variant
      A named toolchain that a ``soc.yaml`` declares for a
      :term:`platform`. The framework ships some variants in
      ``cmake/toolchains/``. See :ref:`toolchains-variants`.

   package
      A directory that adds modules, targets, or examples to the framework,
      found by package discovery. It can sit outside the framework checkout
      or under its ``packages/`` directory. See :ref:`package-layout` and
      :ref:`package-discovery`.

   target root
      A directory that holds SoC directories: ``lib/target`` of the framework
      and the targets directory of each discovered :term:`package`. That
      directory is ``targets`` unless the package manifest sets
      ``layout.targets``. SoC names are unique across all target roots. See
      :ref:`soc-yaml-soc-directory`.

   workspace target
      A manifest in the ``targets/`` directory at the repository root, which
      you pass to ``cim init --target`` to set up a workspace. It is not a
      build :term:`target` and is unrelated to :envvar:`DXRT_TARGET`. See
      :ref:`reference-workspace`.

   signal chain
      The model in which :term:`nodes <node>` pass :term:`buffers <buffer>`
      along to process data, and the YAML file that declares the targets,
      chains, and links of an application. See :doc:`../explanation/signal-chain` and
      :doc:`signal-chain-yaml-syntax`.

   pipeline
      The complete processing definition: a set of :term:`chains <chain>`
      plus their :term:`nodes <node>` and parameters. The same definition is
      available to every :term:`host`.

   chain
      One end-to-end processing path of a :term:`signal chain`, made of
      :term:`nodes <node>` in a fixed order. See :doc:`../explanation/pipeline-architecture`.

   node
      The basic processing unit: it takes input, does one job, and produces
      output. See :doc:`../explanation/signal-chain` and
      :doc:`signal-chain-api`.

   buffer
      The reference-counted block of samples passed between
      :term:`nodes <node>`. One node's output buffer is the next node's input.
      See :ref:`signal-chain-api-buffer`.

   segment
      The contiguous part of a :term:`chain` that runs on a single
      :term:`host` (``ChainSegment``). A chain always runs as one or more
      segments. See :doc:`pipeline-runtime`.

   host
      A processing unit (CPU, DSP, MCU) running part of the
      :term:`pipeline`. It is not the ``host`` :term:`target`, which names the
      build machine. Exactly one host is the parent; the rest are
      children. The ``PipelineManager`` runs on the parent host and owns the
      pipeline definition and the chain lifecycle across all hosts. The
      ``HostRuntime`` runs on every host, creates and drives that host's
      :term:`segments <segment>`, and routes data to and from remote
      segments. See :doc:`pipeline-runtime`.

   executor
      The strategy that decides how the ``poll()`` functions of
      :term:`segments <segment>` are scheduled: threads, a workqueue, or a
      cooperative main loop (``TaskExecutor``). See
      :ref:`pipeline-runtime-executors`.

   message link
      The pluggable channel, such as shared memory or sockets, that carries
      control and data messages between :term:`hosts <host>` (``MessageLink``).
      Also called a transport. See :doc:`message-router`.

   component
      A node, port, or link implementation that a component descriptor
      declares in YAML, with its parameters and build integration. See
      :doc:`component-yaml-syntax`.

   Codegen CLI
      The ``datax-rt`` command. It validates :term:`signal chain` YAML files
      and generates applications from them. See :ref:`about-codegen` and
      :ref:`cli-guide`.

   module
      A unit of code that a :term:`package` registers with
      ``register_module()`` in its ``modules/CMakeLists.txt``; it provides
      :term:`components <component>`. ``compatibility.yaml`` names modules by
      id. See :ref:`package-layout`.

   port
      A transport endpoint of a link: a component descriptor of ``type:
      port`` that declares the transports and platforms it supports. A link
      descriptor names the port slots that its two ends must fill. See
      :doc:`component-yaml-syntax`.

   link profile
      A named way of connecting two targets, which a ``soc.yaml`` declares
      for a subsystem. The resolver picks the profile that two targets share,
      or the one that ``use:`` names in a ``links:`` entry of the signal chain.
      See :doc:`signal-chain-yaml-syntax` and :ref:`soc-yaml`.

   package root
      The directory that the build treats as one :term:`package`. The files
      that make a directory a package root are in :ref:`package-layout`, and
      how packages are found is in :ref:`package-discovery`.

Related
-------

* :doc:`index`: the other reference groups.
* :doc:`../explanation/index`: the design explanations that use these terms.
