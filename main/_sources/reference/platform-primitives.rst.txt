.. doc-type: reference; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-platform-primitives:

Platform Primitives
===================

.. description::

   Look up the thread, mutex and semaphore facade APIs and how each platform
   base implements them on POSIX, Zephyr and bare metal.

This page lists the platform-neutral primitives that core code uses and the
behavior behind them on each :term:`platform`, for integrators and
contributors. The reasons for the facade-plus-base design
and the selection mechanism are in :doc:`../explanation/platform-abstraction`.

Threading
---------

``Thread`` (``lib/core/thread.hpp``) is the public threading API. It is a static
façade --- you do not instantiate it --- offering:

* ``Thread::spawn(callable)`` --- run a callable on a new thread, returning a
  ``JoinHandle<R>`` where ``R`` is the callable's return type.
* ``Thread::Builder`` --- configure ``stack_size``, ``name`` and ``priority``
  before spawning.
* ``Thread::yield()`` / ``sleep_ms()`` / ``sleep_us()`` --- current-thread
  operations.

``JoinHandle<T>`` owns the running thread: it is move-only, and ``join()``
blocks until completion and returns the result as ``Option<T>``. Its destructor
joins automatically if you never called ``join()`` explicitly.

Thread priority is expressed platform-neutrally via ``ThreadPriority`` (``Low``,
``Normal``, ``High``, ``Realtime``); each base maps it onto the native scheme.

Thread Base Contract
--------------------

Every ``detail::ThreadBase`` provides the same private contract that the facade
builds on: ``create_impl()``, ``join_impl()``, ``is_created_impl()``, and the
static ``yield_impl()`` / ``sleep_ms_impl()`` / ``sleep_us_impl()``. The three
implementations differ as follows (the fallback base
``lib/core/thread_base.hpp`` behaves like the bare-metal column, except that
its sleeps and yield do nothing):

.. list-table::
   :widths: 16 28 28 28
   :header-rows: 1

   * - Aspect
     - POSIX
     - Zephyr
     - Bare-metal (no-OS)
   * - Backing primitive
     - ``pthread``
     - ``k_thread`` (dynamic)
     - none (the callable is stored)
   * - ``create_impl``
     - ``pthread_create`` with attrs
     - ``k_thread_stack_alloc`` + ``k_thread_create`` (requires
       ``CONFIG_DYNAMIC_THREAD``)
     - stores the callable data; no thread spawned
   * - ``join_impl``
     - ``pthread_join``
     - ``k_thread_join``
     - **runs the callable synchronously** on ``join()``
   * - Priority mapping
     - 1--99 (``Low=1 … Realtime=99``)
     - K_PRIO (``Low=10 … High=0``, ``Realtime`` cooperative)
     - ignored
   * - ``sleep`` / ``yield``
     - ``usleep`` / ``sched_yield``
     - ``k_msleep``/``k_usleep`` / ``k_yield``
     - ``no_os_mdelay`` / ``no_os_udelay`` / empty ``yield_impl``

Mutex
-----

``Mutex<T>`` (``lib/core/mutex.hpp``) follows the same façade pattern and
*guards a value* rather than exposing bare lock and unlock. ``lock()`` returns a
``MutexGuard`` that unlocks on destruction and dereferences to the protected
value:

.. code-block:: cpp

   Mutex<Queue<ControlMessage>> m_command_queue;
   // ...
   auto q = m_command_queue.lock(); // guard; unlocks at end of scope
   q->push(msg);                    // access the protected value through the guard

``Mutex<void>`` is the value-less variant for pure mutual exclusion.
``try_lock()`` returns ``Option<MutexGuard>`` --- ``None`` if the lock was not
acquired. The per-platform ``detail::MutexBase`` supplies ``lock_impl()``,
``try_lock_impl()`` and ``unlock_impl()``:

.. list-table::
   :widths: 22 78
   :header-rows: 1

   * - Platform
     - Backing primitive
   * - POSIX
     - ``pthread_mutex_t`` (``pthread_mutex_lock`` / ``trylock`` / ``unlock``).
   * - Zephyr
     - ``k_mutex`` (``k_mutex_lock`` with ``K_FOREVER`` / ``K_NO_WAIT``).
   * - Bare-metal (no-OS)
     - ``no_os_mutex`` --- real interrupt protection. ``try_lock`` falls back to
       a blocking lock (the no-OS SDK has no try-lock).
   * - else (no-op)
     - empty lock/unlock for single-threaded builds.

Semaphore
---------

``Semaphore`` (``lib/core/semaphore.hpp``) is a semaphore for signalling
between threads. ``give()`` increments the count; ``take(timeout_ms)`` blocks
until the count is positive or the timeout expires, returning ``true`` on
success. The return value is ``[[nodiscard]]``.

.. list-table::
   :widths: 22 78
   :header-rows: 1

   * - Platform
     - Notes
   * - POSIX
     - ``sem_t``; full counting semaphore, all timeouts honoured via
       ``CLOCK_MONOTONIC``.
   * - Zephyr
     - ``k_sem``; full counting semaphore, all timeouts honoured.
   * - Bare-metal (no-OS)
     - Binary semaphore only (``initial > 1`` clamped to 1). ``take()`` always
       blocks indefinitely --- ``timeout_ms`` is accepted for API compatibility
       but has no effect.
   * - else (no-op)
     - ``take()`` always returns ``true``; for single-threaded builds.

Related
-------

* :doc:`../explanation/platform-abstraction`: why the primitives use a
  facade plus a platform base, and how the build selects the base.
* :doc:`threading-model`: the ownership and queueing rules built on these
  primitives.
* :ref:`reference-cmake-integration`: the CMake inputs that select the
  platform.
