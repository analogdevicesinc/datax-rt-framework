.. doc-type: explanation; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _threading-model:

Threading Model
===============

.. description::

   Why each segment has one owner, how control requests reach it, and what
   that costs compared with locking node state.

Each segment's nodes are processed by one owner at a time. This ownership rule
lets node code read and update its own state without taking a framework lock,
while work arriving from other threads is handed to the owner to apply. The
same rule works with both a cooperative main loop and threaded executors. This
page explains why the runtime uses ownership instead of locks around node
state; the exact guarantees are in :doc:`../reference/threading-model`.

Each :term:`segment` is driven by an :term:`executor`. The runtime separates
two kinds of activity:

* **Control plane:** state changes, parameter updates, taps, and
  reconfiguration are queued and applied by the owner at a polling boundary.
* **Data plane:** produced blocks are handed directly to the next segment,
  rather than making node code participate in synchronization.

.. mermaid::

   flowchart LR
      subgraph Control["Control plane"]
         direction LR
         Req["Requests from<br/>any thread"] --> Q["Queue"]
         Q --> Apply["Owner applies<br/>at poll()"]
      end
      subgraph Data["Data plane"]
         direction LR
         Prod["Producing<br/>segment"] --> Slot["One-block<br/>input slot"]
         Slot --> Cons["Next segment<br/>works on it"]
      end

      style Req fill:#FFE4B5,stroke:#333,color:#000
      style Q fill:#87CEEB,stroke:#333,color:#000
      style Apply fill:#90EE90,stroke:#333,color:#000
      style Prod fill:#90EE90,stroke:#333,color:#000
      style Slot fill:#87CEEB,stroke:#333,color:#000
      style Cons fill:#90EE90,stroke:#333,color:#000

This avoids running a node hook concurrently with an external request and
keeps the processing path small. It also means calls that accept a control
request do not imply that every remote host has completed it. The exact
thread guarantees, queue behavior, lock ordering, and known limits are listed
in :doc:`../reference/threading-model`.

Within one segment, buffers move through the nodes as each node polls. At a
segment boundary, the runtime uses a one-block input slot: a newer block can
replace an older pending one so a slow consumer does not stall its producer.
Transport-specific flow control, when present, is handled by the message link.

For executor choices and their scheduling behavior, see
:doc:`../reference/pipeline-runtime`; for the broader distributed runtime, see
:doc:`pipeline-architecture`.

Trade-offs
----------

Ownership replaces locks around node state, and that choice has costs on both
sides:

* **No locks in node code.** A node's state is read and updated only by its
  owner, so node authors do not take a framework lock. The runtime keeps a few
  narrow locks of its own, listed in :doc:`../reference/threading-model`.
* **Requests wait for a polling boundary.** Because requests are queued and
  applied by the owner, a call that accepts a request returns before the
  change takes effect, and does not imply that every remote host has completed
  it.
* **Slow consumers lose blocks, not time.** The one-block input slot keeps a
  slow consumer from stalling its producer, at the cost that an older pending
  block is replaced by a newer one.

Related
-------

* :doc:`../reference/threading-model`: the ownership, queueing, locking and
  shutdown rules.
* :doc:`signal-chain`: the node and buffer model a segment drives.
* :doc:`pipeline-architecture`: how segments and hosts are coordinated.
* :doc:`platform-abstraction`: the platform primitives under the executors.
