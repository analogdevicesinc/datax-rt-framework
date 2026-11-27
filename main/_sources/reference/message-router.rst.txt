.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _message-router:

Message Router
==============

.. description::

   The routes, reachability, message forwarding, and pipeline-runner
   integration of ``MessageRouter``.

This page specifies the routes, topology-derived reachability, message
forwarding, and pipeline-runner integration for ``MessageRouter``, for
integrators and contributors. For why a
:term:`host` combines links behind a router, see
:doc:`../explanation/composite`.

Routing Model
-------------

The router is constructed with the local ``HostId`` and a set of routes. Each
``LinkRoute`` pairs a child ``MessageLink`` with the hosts directly
reachable through it (``LinkRoute::peers``). The router builds a map
from ``HostId`` to child link. If a host is registered on more than one route,
the first route wins.

A route may have an empty ``peers`` list. Such a link is a derive link: when
network topology is supplied, the router discovers reachable hosts not
explicitly listed on routes.

Network Topology
****************

Each ``TopologyEdge`` represents a bidirectional physical connection between
two hosts:

.. code-block:: cpp

   using TopologyEdge = atl::Pair<HostId, HostId>;

Given a topology graph, the router uses breadth-first search to derive routes
for hosts not listed in a route's ``peers``. Leaf hosts can configure a single
link with no explicit peers; hub hosts can route to non-adjacent hosts through
the appropriate child link.

Outbound Messages
-----------------

Every ``send()`` overload selects a child link using ``dest_host``:

* Unicast ``DataMessage``, ``SetParamMessage``, ``TapMessage``, and addressed
  ``ControlMessage`` instances are delegated to the matching child link.
  Unknown destinations return ``false`` and log an error.
* A broadcast control message (``dest_host`` is ``None``) is delivered locally
  and sent as unicast copies to each direct peer. Relay hosts propagate it.
* ``NodeInfoMessage`` has no destination. If a ``PipelineMessageHandler`` is
  registered locally, the message is delivered to it. Otherwise the router
  forwards it towards the manager host (``Pipeline::manager_host``); without a
  route to the manager, it logs a warning and returns ``false``. Worker and
  relay hosts rely on this route for node discovery.

Inbound Messages
----------------

The router registers as listener on each child link. ``poll()`` polls each
child link in turn and processes each received message:

* A message addressed to the local host is delivered to its
  ``HostMessageHandler``.
* Node info follows the same rule as outbound node info: it goes to the local
  ``PipelineMessageHandler`` if one is registered, and is otherwise forwarded
  towards the manager host.
* A message addressed elsewhere is forwarded through the route map to the
  child link that reaches the destination. If there is no route, it is logged
  and dropped.
* A broadcast control message is delivered locally and forwarded to every
  direct peer except the link on which it arrived, preventing an echo to the
  sender.

.. _composite-pipeline-integration:

Pipeline Integration
--------------------

A ``Pipeline`` carries topology as a ``Vector<TopologyEdge>`` alongside its
chains. The multi-link overloads of ``create_pipeline_manager`` and
``run_host`` in ``pipeline_runner.hpp`` take a span of ``LinkRoute`` and
construct the router internally. They pass ``pipeline.topology`` and
``pipeline.manager_host``, and derive the peer set from pipeline host
assignments. ``create_pipeline_manager`` also
calls ``connect()`` and returns ``nullptr`` if it fails.

The overloads can be used without constructing ``MessageRouter`` directly:

.. code-block:: cpp

   run_host(PIPELINE, factory, atl::make_rc<AcmeLink>(HostA53));

For hosts with multiple directly-connected peers, provide route pairs:

.. code-block:: cpp

   LinkRoute routes[] = {
       {.link = a53_link, .peers = {HostA53}},
       {.link = linux_link, .peers = {HostLinux}},
   };
   run_host(PIPELINE, factory, routes);

``AcmeLink`` above represents a package-provided link implementation. The
framework provides ``LocalLink``, ``InProcessLink``, ``StreamLink``, and
``ShmLink``; see :ref:`pipeline-runtime-links`.

Implementation
--------------

``MessageRouter`` is implemented in ``lib/core/message_router.hpp`` and
``lib/core/message_router.cpp``. Router-building overloads are in
``pipeline_runner.hpp`` and ``pipeline_runner.cpp``. See the generated
:doc:`API reference <../api/index>` for class declarations.

Related
-------

* :doc:`../explanation/composite`: why a host combines links behind a
  router.
* :doc:`pipeline-runtime`: the message-link implementations.
