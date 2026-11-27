.. doc-type: landing; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-runtime:

Runtime and Pipeline
====================

.. description::

   Contracts, states, and options of the DataX-RT runtime: the signal chain
   API, pipeline, router, threading, external nodes, shell, logging, and
   profiling.

This section is for application developers and integrators who need the exact
contract of the runtime while an application runs. It does not hold
procedures, which are in :ref:`how-to`, or the reasoning behind the design,
which is in :ref:`explanation-runtime`.

* :doc:`signal-chain-api`: the node, buffer, and parameter interfaces.
* :doc:`pipeline-runtime`: the pipeline classes, states, executors, and links.
* :doc:`message-router`: routes, reachability, and message forwarding.
* :doc:`threading-model`: ownership, queueing, locking, and shutdown.
* :doc:`platform-primitives`: the thread, mutex, and semaphore facades on
  each platform.
* :doc:`external-node`: the contract of the ``external`` node.
* :doc:`pipeline-shell-commands`: the commands of the pipeline shell.
* :doc:`logging`: log levels, CMake presets, and the logging API.
* :doc:`profiling`: the profiling build flags, trace tracks, and API.

.. toctree::
   :hidden:
   :maxdepth: 1

   signal-chain-api
   pipeline-runtime
   message-router
   threading-model
   platform-primitives
   external-node
   pipeline-shell-commands
   logging
   profiling
