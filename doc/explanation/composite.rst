.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _message-router-concept:

Routing Across Multiple Links
==============================

.. description::

   Why a host with several physical links presents them as one message link,
   and how routes differ from topology.

A :term:`host` can be connected to different peers through different physical
media, for example a serial stream to one peer and a hardware channel to
another. A single :term:`message link` implementation represents one such
transport, so that host needs a way to present several links to the rest of the
runtime as one connection.

``MessageRouter`` provides that boundary. The runtime sends and receives
messages through the usual ``MessageLink`` interface, while the router selects
a child link for each destination and can relay traffic between links. This
keeps the pipeline manager and host runtime independent of the physical route
between hosts.

.. mermaid::

   flowchart TB
      subgraph Hub["Hub host"]
         Router["MessageRouter"]
         Stream["Stream link"]
         Device["Hardware link"]
         Router --> Stream
         Router --> Device
      end
      PeerA["Stream peer"]
      PeerB["Hardware peer"]
      Stream <--> PeerA
      Device <--> PeerB
      style Router fill:#DDA0DD,stroke:#333,color:#000
      style Stream fill:#87CEEB,stroke:#333,color:#000
      style Device fill:#87CEEB,stroke:#333,color:#000
      style PeerA fill:#90EE90,stroke:#333,color:#000
      style PeerB fill:#90EE90,stroke:#333,color:#000

The router's route view and the network's physical topology answer related but
different questions. A route associates a directly reachable peer with the
link to use; topology describes how hosts are connected across links. Keeping
these separate lets a host send toward a non-adjacent destination without
embedding transport choices in node or pipeline code.

The runtime helpers can create the router from a pipeline's topology and the
host's configured links. The route and relay rules, overloads, and message
handling details are specified in :doc:`../reference/message-router`.
For the general message-link implementations, see
:doc:`../reference/pipeline-runtime`.

Related
-------

* :doc:`pipeline-architecture`: how hosts, segments and message links fit
  together.
* :doc:`../reference/message-router`: route and relay rules.
* :doc:`../reference/pipeline-runtime`: the general message-link
  implementations.
