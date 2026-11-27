.. doc-type: explanation; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _signal-chain:

Signal Chain Concepts
=====================

.. description::

   How nodes, buffers and parameters form a signal chain, and how data moves
   through it, before any distribution across hosts.

DataX-RT processes data by passing it through a :term:`chain` of :term:`nodes
<node>`: each node takes data in, does one job, and hands its result to the
next. This page explains how that model fits together. The exact node, buffer,
and parameter interfaces are listed in :doc:`../reference/signal-chain-api` and
the generated :doc:`../api/framework/core` reference.

For a hands-on walkthrough that builds a node, its component YAML, CMake
wiring, and factory hook-up, see :doc:`../examples/custom-node`.

Overview
--------

A :term:`signal chain` is an ordered sequence of nodes. Each node consumes an
input buffer, produces an output buffer, and may hold state or configuration
for its work. Neighboring nodes share the same :term:`buffer` object: one
node's output becomes the next node's input, so passing data locally does not
require copying it.

.. mermaid::

   flowchart LR
      In[("input buffer")] --> N1["Source node"]
      N1 -->|"shared buffer"| N2["Processing node"]
      N2 -->|"shared buffer"| N3["Sink node"]
      N3 --> Out[("output buffer")]
      style In fill:#87CEEB,stroke:#333,color:#000
      style Out fill:#87CEEB,stroke:#333,color:#000
      style N1 fill:#90EE90,stroke:#333,color:#000
      style N2 fill:#90EE90,stroke:#333,color:#000
      style N3 fill:#90EE90,stroke:#333,color:#000

The first node is a **source**. It has no upstream input, so it must create the
output buffer that starts the flow. A node in the middle consumes its
neighbor's output and produces a new one. The last node is a **sink**; its
output is consumed locally or passed across a host boundary when the chain is
distributed.

A :term:`segment` is the part of a chain that runs on one :term:`host`. It owns
and drives its local nodes; the distributed model and segment boundaries are
explained in :doc:`pipeline-architecture`.

.. _signal-chain-lifecycle:

Lifecycle
---------

Nodes move through a lifecycle as their segment is configured, started,
resumed, paused, and stopped. The progression separates setup from active data
processing: configuration establishes buffers and initial values, start
prepares per-run state, and polling performs the node's work while running.
Pausing suspends processing without necessarily discarding that state; stopping
releases it. The transition methods and their signatures are in
:ref:`signal-chain-api-lifecycle`.

.. _buffer-and-bufferconfig:

Buffer and BufferConfig
-----------------------

A buffer is a block of sample data with a ``BufferConfig`` that describes its
shape. A buffer also tracks whether its data is ready to be consumed. The
producer marks its output ready after writing, and the consumer marks its input
available again after reading. This small handshake lets adjacent nodes share
buffers while keeping the flow explicit.

A node keeps handles to its input and output buffers. The segment connects a
chain by passing each node's output buffer to its downstream neighbor. Each
buffer has a layout describing how samples and channels occupy memory; that
layout is shared with the downstream node and can be converted when needed.
See :ref:`signal-chain-api-buffer` for the supported layouts and access
operations.

A segment polls its nodes in chain order. When a node has input available and
room in its output, it processes the samples and signals that output as ready;
the next node can then consume the same buffer. The runtime wiring and the
single-slot boundary between distributed segments are described in
:doc:`pipeline-architecture` and :doc:`threading`.

Parameters
----------

Parameters let a node expose configuration without making the segment depend
on its implementation. Some values apply to a whole node; others can vary by
channel. Initial values arrive during configuration, while later updates are
applied at runtime and retained across reconfiguration. The parameter value
shape, update operations, and reporting types are listed in
:ref:`signal-chain-api-parameters`.

Related
-------

* :doc:`pipeline-architecture`: how chains are divided into segments and
  coordinated across hosts.
* :doc:`threading`: how a segment's exclusive ownership supports node
  processing without external locks.
* :doc:`../reference/signal-chain-api`: node lifecycle, buffers, and
  parameter contracts.
* :doc:`../examples/custom-node`: implement and wire a node step by step.
