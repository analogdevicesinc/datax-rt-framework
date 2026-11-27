.. doc-type: explanation; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _pipeline-architecture:

Pipeline Architecture
=====================

.. description::

   Why the runtime divides a chain into segments and separates coordination
   from processing across hosts.

A pipeline is a processing definition shared by the hosts that run it. Each
host works on its part of that definition, while the framework coordinates the
parts as one chain. This page explains why the runtime divides a chain into
segments and separates coordination from processing. For the exact runtime
interfaces, states, executors, and message-link inventory, see
:doc:`../reference/pipeline-runtime`.

From Definition to Runtime
--------------------------

A :term:`pipeline` contains :term:`chains <chain>`; a chain is an ordered
sequence of :term:`nodes <node>`. A chain that crosses :term:`host` boundaries
is divided into contiguous :term:`segments <segment>` (``ChainSegment``), one
for each host that runs part of it. A chain on one host
is still represented by a segment. This lets nodes keep the same processing
model regardless of whether their neighbors are local or remote; the node and
buffer model is explained in :doc:`signal-chain`.

.. mermaid::

   flowchart TB
      Def["Pipeline definition"]
      Def --> Parent["Parent host"]
      Def --> Child["Child host"]
      subgraph Parent
         PM["PipelineManager"] --> HR0["HostRuntime"] --> S0["ChainSegment"]
      end
      subgraph Child
         HR1["HostRuntime"] --> S1["ChainSegment"]
      end
      S0 <--> Link["MessageLink"] <--> S1
      style Def fill:#FFE4B5,stroke:#333,color:#000
      style PM fill:#DDA0DD,stroke:#333,color:#000
      style HR0 fill:#DDA0DD,stroke:#333,color:#000
      style HR1 fill:#DDA0DD,stroke:#333,color:#000
      style S0 fill:#90EE90,stroke:#333,color:#000
      style S1 fill:#90EE90,stroke:#333,color:#000
      style Link fill:#87CEEB,stroke:#333,color:#000

The same definition is available at each host. Each host constructs and runs
only the segments assigned to it. A segment boundary therefore separates
where work runs, not what the chain means: data and configuration must cross
the boundary so downstream nodes can operate as though the chain remained
continuous.

Coordination and Execution
--------------------------

The parent host has two roles. Its ``PipelineManager`` owns the pipeline-level
view and coordinates lifecycle requests across hosts. Like every other host,
it also has a ``HostRuntime`` that manages its local segments. A child host
needs only a ``HostRuntime``: it handles messages for that host and runs its
assigned segments.

This split keeps global coordination out of the node-processing path. The
manager expresses a desired chain state; each host advances its local work
when it processes the request. The states are deliberately aligned across the
manager and segments, while a segment has an additional construction step
before it is ready. The exact states and transition sequence are listed in the
:ref:`pipeline-runtime-states` reference.

A segment is the unit of execution. Its executor repeatedly calls the
segment's polling work, allowing the processing model to stay the same when a
target uses a cooperative main loop, per-task threads, or a work queue. The
executor choices and their scheduling contracts are in
:ref:`pipeline-runtime-executors`.

Data Across Segment Boundaries
------------------------------

Within a segment, adjacent nodes share buffers. Across segments, the runtime
transfers data and configuration through a message link. The receiving host
hands the message to the segment assigned to its destination. This allows a
chain to cross hosts without giving node code responsibility for transport.

A segment may need its input layout before processing data. Configuration
therefore travels downstream along the chain, and a later layout change can
reconfigure downstream segments without changing the chain's logical order.
For the one-slot input and thread-ownership implications, see
:doc:`threading`.

A host may connect to peers through more than one physical medium. In that
case, the normal message-link interface can be backed by a router that selects
a link and relays traffic; see :doc:`composite` for the design and
:doc:`../reference/message-router` for routing behavior.

Related
-------

* :doc:`signal-chain`: how nodes, buffers, and parameters form a chain.
* :doc:`threading`: why requests are queued while each segment has one
  owner.
* :doc:`../reference/pipeline-runtime`: runtime types, state transitions,
  executor and message-link contracts, and source-file locations.
* :doc:`../reference/message-router`: routing rules for a host with multiple
  links.
