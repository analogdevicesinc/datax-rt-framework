.. doc-type: landing; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _explanation-runtime:

Runtime Model
=============

.. description::

   How signal chains, pipelines, hosts and threads fit together at run time.

For application developers, integrators, and contributors. How signal chains,
pipelines, hosts, and threads fit together at run time. Contracts and
inventories are in :ref:`reference-runtime`.

* :doc:`signal-chain`: the core model of nodes, buffers, and parameters.
* :doc:`pipeline-architecture`: the distributed pipeline, chain, and segment
  model, lifecycle, and message links.
* :doc:`composite`: the message router for multi-link and multi-hop traffic.
* :doc:`threading`: state ownership and when control requests take effect.
* :doc:`platform-abstraction`: how one codebase runs across POSIX, Zephyr, and
  bare metal.

.. toctree::
   :maxdepth: 1
   :hidden:

   signal-chain
   pipeline-architecture
   composite
   threading
   platform-abstraction
