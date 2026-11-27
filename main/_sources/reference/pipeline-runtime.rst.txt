.. doc-type: reference; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _pipeline-runtime:

Pipeline Runtime
================

.. description::

   The runtime roles, chain and segment states, executor operations, message
   links, and core source files of the pipeline.

This page lists the runtime states, :term:`executor` operations,
:term:`message link` implementations, and core source files, for application
developers, integrators, and contributors. For the
reasoning behind the runtime structure, see
:doc:`../explanation/pipeline-architecture`; for concurrency guarantees, see
:doc:`threading-model`.

Runtime Roles
-------------

.. list-table::
   :header-rows: 1
   :widths: 24 76

   * - Type
     - Responsibility
   * - ``PipelineManager``
     - Parent-host coordinator. Owns the pipeline definition and coordinates
       lifecycle commands across hosts.
   * - ``HostRuntime``
     - Per-host runtime. Creates and manages local segments, handles messages,
       and routes data to and from remote segments.
   * - ``ChainSegment``
     - Contiguous portion of a chain assigned to one host; owns and polls its
       nodes.
   * - ``TaskExecutor``
     - Scheduling interface that repeatedly runs a segment's polling function.
   * - ``MessageLink``
     - Transport interface for control and data messages between hosts.

.. _pipeline-runtime-states:

Chain and Segment States
------------------------

The pipeline manager tracks a chain through these states and commands:

.. list-table::
   :header-rows: 1
   :widths: 20 24 56

   * - Chain state
     - Command to next state
     - Meaning
   * - ``UNLOADED``
     - ``LOAD``
     - No segments have been created.
   * - ``IDLE``
     - ``START``
     - Segments are configured and ready to start.
   * - ``PAUSED``
     - ``RESUME``
     - Nodes have started but are not actively polling.
   * - ``RUNNING``
     - ``PAUSE``
     - Nodes actively poll and process data.
   * - ``PAUSED``
     - ``STOP``
     - Run-time state is released and the chain returns to ``IDLE``.
   * - ``IDLE``
     - ``UNLOAD``
     - Segments are removed.

Segments use ``SegmentState``: ``LOADED → IDLE → PAUSED → RUNNING``. A chain's
``UNLOADED`` state precedes segment creation; on ``LOAD``, each segment is
created and configured through to ``IDLE``. ``set_state(target, chain_id)``
steps through intermediate states in either direction. A call queues the
request; ``PipelineManager::poll()`` sends commands. See
:doc:`threading-model` for when requests are applied and how failures are
reported.

.. _pipeline-runtime-executors:

Executor Operations
-------------------

``task_executor.hpp`` defines these operations:

``submit(poll_fn)``
    Repeatedly runs ``poll_fn`` until stopped. Returns a task ID and a
    ``TaskNotifier``; segment posts and deliveries notify it so the executor
    can poll promptly. An executor that polls every task regardless of
    notifications may return a null notifier.
``stop(id)``
    Stops the task. After it returns, that task is no longer running and will
    not run again. ``HostRuntime`` calls it while unloading a segment, not
    from inside the task.
``run_pending()``
    Runs one round of tasks for cooperative executors; it is a no-op for
    executors that schedule tasks themselves.

Implementations:

.. list-table::
   :header-rows: 1
   :widths: 28 72

   * - Executor
     - Scheduling behavior
   * - ``CooperativeExecutor``
     - Creates no threads. ``run_pending()`` polls each task once on the
       caller's thread. Used on bare metal and in deterministic tests.
   * - ``ThreadPerTaskExecutor``
     - Uses one thread per task on POSIX and Zephyr. Stack size, priority, and
       ``poll_interval_us`` are configurable. Between polls, the thread waits
       for a notification or until the interval elapses.
   * - ``KWorkExecutor``
     - Zephyr implementation using ``k_work_delayable`` on a workqueue started
       by the caller (``Config::queue``), or the system workqueue when unset.
       Notification schedules work; otherwise polling occurs by
       ``poll_interval_us`` rounded up to a kernel tick. Tasks share the
       queue's thread and have no per-task stacks.

.. _pipeline-runtime-links:

Message Links
-------------

The framework provides these ``MessageLink`` implementations:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Link
     - Mechanism
   * - ``LocalLink`` (``lib/core/``)
     - Single host; delivers control messages directly to the local listener.
   * - ``InProcessLink`` (``lib/modules/``)
     - Multiple hosts in one process, using message queues drained by
       ``poll()``.
   * - ``StreamLink`` (``lib/modules/``)
     - Byte stream such as UART or TCP, through a pluggable ``StreamPort``;
       framing, CRC checking, and credit-based flow control.
   * - ``ShmLink`` (``lib/modules/zephyr/``, ``lib/modules/posix/``)
     - Shared memory between two cores. The Zephyr implementation uses an
       ``spsc_pbuf`` ring per direction, one packet per message; sends wait for
       room and drop a message after the write timeout. The POSIX peer uses
       the same rings through ``/dev/mem``.

The serialized links share their message encoding in
``core/message_codec.hpp``. When a host must connect through multiple media,
see :doc:`message-router` for the routing contract.

Core Source Files
-----------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - File
     - Contents
   * - ``pipeline.hpp/cpp``
     - Pipeline, Chain, Node definitions and validation.
   * - ``pipeline_manager.hpp/cpp``
     - Parent-host coordinator.
   * - ``host_runtime.hpp/cpp``
     - Per-host segment manager.
   * - ``chain_segment.hpp/cpp``
     - Execution of one host's portion of a chain.
   * - ``node_factory.hpp``
     - Explicit node registration.
   * - ``pipeline_runner.hpp/cpp``
     - ``create_pipeline_manager()`` and ``run_host()`` entry points.
   * - ``message_link.hpp``
     - Abstract message-link interface.
   * - ``message_codec.hpp/cpp``
     - Encoding for serialized messages.
   * - ``link_messages.hpp``
     - Control and data message types.
   * - ``task_executor.hpp``
     - Abstract executor interface.
   * - ``cooperative_executor.hpp``
     - Cooperative, single-threaded executor.
   * - ``thread_per_task_executor.hpp`` (``lib/modules/``)
     - Platform-specific one-thread-per-task executor.
   * - ``kwork_executor.hpp`` (``lib/modules/zephyr/``)
     - Zephyr workqueue executor.

See :doc:`threading-model` for ownership, queues, lock ordering, input-slot
behavior, shutdown, and known limits.

Related
-------

* :doc:`../explanation/pipeline-architecture`: the reasoning behind the
  runtime structure.
* :doc:`threading-model`: ownership and locking.
* :doc:`message-router`: routing between several links.
