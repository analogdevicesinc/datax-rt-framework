.. doc-type: reference; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _threading-model-reference:

Threading Model Rules
=====================

.. description::

   Ownership, queueing, data handoff, locking, shutdown, and known limits of
   the DataX-RT runtime's threads.

This page specifies the ownership, queueing, data handoff, locking, shutdown,
and known limitations of the runtime's threading model, for application
developers and contributors. The design rationale
is in :doc:`../explanation/threading`; :term:`executor` scheduling is in
:doc:`pipeline-runtime`.

Ownership
---------

.. list-table::
   :header-rows: 1
   :widths: 29 30 41

   * - State
     - Owner
     - How other threads reach it
   * - ``PipelineManager`` requests
     - Thread calling ``PipelineManager::poll()``.
     - ``set_state()``, ``set_param()``, ``set_tap()``, and ``clear_tap()``
       queue requests.
   * - ``HostRuntime`` command machine and segment-map spine
     - Runner (thread calling ``try_advance()``).
     - ``on_control_message()`` queues commands. Usually callbacks run from
       link or manager polling on the runner; ``StreamLink`` and ``ShmLink``
       can also pump RX from a segment thread while ``send()`` waits.
   * - A segment's nodes, state, tap, and working input
     - Its executor task while submitted; the holder before ``submit()`` and
       after ``stop()``.
     - ``ChainSegment::post()`` queues commands and
       ``ChainSegment::deliver()`` hands over data.

The manager and command machine stay on one thread. A segment changes hands
when ``TaskExecutor::submit()`` submits it to a task and when
``TaskExecutor::stop()`` returns it to the caller. Those handovers prevent
concurrent access to nodes, but do not require every hook to run on the thread
that calls ``poll()``:

* The tap segment is configured, started, and polled once by the thread
  calling ``init_tap()``, before its task is submitted.
* On teardown, unloading stops the task, then pauses and stops a still-running
  segment on the runner. Normal manager transitions issue ``PAUSE`` and
  ``STOP`` before ``UNLOAD``; the destructor can unload directly from
  ``RUNNING``.

Nodes can retain state across lifecycle hooks without a lock, but must not
assume which thread invokes those hooks.

Control Plane
-------------

PipelineManager
***************

The owning thread constructs the manager, calls ``init_tap()`` during setup,
and calls ``poll()``. Any thread may call the other methods, including from a
node's ``poll()`` or a node-info observer.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Method
     - Thread and effect
   * - Constructor, ``init_tap()``
     - Owning thread, before ``poll()`` starts.
   * - ``poll()``, destructor
     - Owning thread.
   * - ``set_node_info_observer()``
     - Owning thread; not from inside the observer. The observer runs within
       ``poll()`` for locally sent or link-received node info.
   * - ``set_state()``, ``set_param()``, ``set_tap()``, ``clear_tap()``
     - Any thread; queues a request for the next ``poll()``.
   * - ``get_chain_state()``, ``get_node_info()``, ``get_tap_node_id()``
     - Any thread.

Mutators validate IDs immediately and return ``false`` for an unknown chain
or node. Otherwise, they queue the request and return ``true`` (accepted).
``poll()`` applies queued requests, pumps the link, then advances the local
``HostRuntime``. Reads show accepted requests, not necessarily completed remote
state: ``get_chain_state()`` reports the requested state, and ``set_param()``
updates the node-info cache immediately. Requests are applied in order.

A failed command send is logged and stops advancement at the last command sent
to the hosts. Repeating the request retries from there; until then,
``get_chain_state()`` still reports the requested state. After more than 64
queued requests, the manager logs a warning; the next ``poll()`` re-arms it.
Because mutators queue work, a node may call ``set_state()`` from ``poll()``,
and the node-info observer may call ``get_node_info()`` without re-entering the
executor or a lock it holds.

HostRuntime and Segments
************************

``HostRuntime`` runs one ``ControlCommand`` at a time. It posts the command to
every segment of the chain and waits until all segments reach the target before
dispatching the next. Upward transitions (``LOAD``/``START``/``RESUME``)
complete when every segment is at or above the target; downward transitions
(``PAUSE``/``STOP``) complete when every segment is at or below it.

A segment applies posted commands at the top of its next ``poll()``, in its
task. ``try_advance()`` checks progress before and after ``run_pending()``. For
``CooperativeExecutor``, a state step takes one poll: ``RUNNING ↔ PAUSED``
takes effect within the next poll, and ``UNLOADED → RUNNING`` takes three
(``LOAD``, ``START``, ``RESUME``).

``LOAD`` creates segments when dispatched. Commands that arrive earlier are
retained as follows:

* An upstream configuration is always retained; only the latest per segment
  is kept.
* A parameter or tap is retained only while ``LOAD`` for its chain is queued.
  The manager sends them behind ``LOAD``; otherwise they are dropped with a
  warning.

``UNLOAD`` is synchronous. ``HostRuntime`` first removes segments from its map
so callbacks cannot find them, stops their tasks, pauses and stops any still
running segments on the runner, and destroys them. Unapplied commands are
dropped. Pre-load state is cleared after nothing can send to the old segments.

Node info is a snapshot each segment takes when entering ``IDLE`` and refreshes
while remaining there after a parameter update or reconfiguration. The runtime
sends snapshots; it does not read node parameters itself.

Data Plane
----------

A producer hands blocks to a segment through ``SegmentInput``
(``core/segment_input.hpp``), a one-block slot:

* A segment or a link that owns its buffer may offer it as ``swap_source``.
  The slot swaps storage with it, returning the slot's previous storage to the
  producer without copying.
* A producer with only a raw pointer is copied into the slot.
* If the slot is full, the newest block replaces the pending block.
* After applying commands, a segment drops a pending block whose layout differs
  from the most recent configuration among those commands.

At the top of ``poll()``, the segment applies commands, swaps the pending block
into its working input, and runs its nodes. Nodes see only that working input.
A block whose layout differs from the current input triggers reconfiguration;
the segment returns to its previous state afterward. Configuration can reach a
segment through ``ConfigureAndIdle`` on ``LOAD``, a config-only upstream
``DataMessage``, or state retained from before ``LOAD``. A tap segment starts in
``RUNNING``; tapping a node sends it a config-only message for that node's
output.

Flow control on a wire is the link's responsibility; the mechanism of each
link is in :ref:`pipeline-runtime-links`.

Locks and Queues
----------------

Cross-thread queues for manager requests, host commands, and segment inboxes
use ``core/mpsc_queue.hpp`` ``MpscQueue`` instances. They are unbounded;
``push()`` does not fail.

The locks that remain are:

* ``HostRuntime::m_segment_entry`` guards the segment map while the runner
  changes its spine and other threads look up segments. It is held for a
  lookup plus ``post()``/``deliver()``, and while ``LOAD`` inserts a segment;
  it is not held across a node hook, ``send()``, ``submit()``, or ``stop()``.
* ``HostRuntime::m_stash`` guards commands kept for segments not yet created.
  It is acquired after ``m_segment_entry``, never before it.
* Each ``SegmentInput`` slot has a mutex held only during a swap or copy.
* Each segment's node-info snapshot has a mutex. The segment writes it; the
  runner copies under ``m_segment_entry``.
* ``PipelineManager`` and ``MpscQueue`` have queue/cache mutexes.

Apart from its input slot and node-info snapshot, segment state is not locked
from outside. ``m_segment_entry`` is taken before the slot, stash, or a queue,
and never with the executor's lock.

Shutdown and Limits
-------------------

The ``PipelineManager`` destructor unloads local segments and joins their
tasks, since their nodes may still call into the manager. Requests not yet
applied are dropped; only ``UNLOAD`` is sent to remote hosts.

Known limits:

* The manager sends ``LOAD``, ``START``, and ``RESUME`` back to back. Each host
  gates the next step only on its own segments. On a multi-host chain, a head
  host may start before a remote downstream host has loaded; blocks sent to a
  segment that does not exist yet are dropped.
* ``StreamLink`` copies each received block twice (wire to link buffer to
  segment). ``SegmentInput`` can accept owned buffers in the future.
  ``ShmLink`` decodes in place in its ring and copies once (ring to segment).

Related
-------

* :doc:`../explanation/threading`: the design rationale.
* :doc:`pipeline-runtime`: executor scheduling and message links.
