.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _platform-abstraction:

Platform Abstraction
====================

.. description::

   Why one codebase runs on POSIX, Zephyr and bare metal through a facade plus
   a platform base, and how the build selects the base.

The framework runs the *same* :term:`node` and :term:`pipeline` code on three
very different :term:`platforms <platform>`: POSIX (Linux), Zephyr RTOS, and
bare-metal / no-OS. This
page explains the mechanism that makes that possible --- a thin
**facade + platform-base** pattern for the low-level primitives (threads,
mutexes and semaphores) plus build-time platform selection. The per-platform
API and behavior tables are in :doc:`../reference/platform-primitives`.

The Facade and the Platform Base
--------------------------------

Core code includes a single platform-neutral header (the *facade*); that header
selects and includes the right per-platform *base* implementation behind the
scenes. Application and node code only ever see the facade types
(``Thread``, ``Mutex<T>``, ``ThreadPriority``, ``Semaphore``); the
platform-specific ``*_base.hpp`` is an implementation detail.

The portability contract is:

* one public API, defined once in ``lib/core/thread.hpp``,
  ``lib/core/mutex.hpp`` and ``lib/core/semaphore.hpp``;
* multiple implementations, one per platform under ``lib/core/<platform>/``;
* the choice made at compile time from a single preprocessor define.

Every platform base provides the same private contract that its facade builds
on, for example ``create_impl()`` and ``join_impl()`` for threads and
``lock_impl()`` and ``unlock_impl()`` for mutexes. Because the contract is
fixed and the choice is made at compile time, the facade adds no run-time
dispatch, and a platform with no native primitive can fall back to a no-op
base instead of changing the callers.

Threads Without a Scheduler
---------------------------

The bare-metal thread base is the case that shows what the pattern buys.
Because there is no scheduler, the "thread" body is not run at ``spawn`` time
--- it executes **synchronously when** ``join()`` **is called**. Sleeps call
the no-OS SDK delay functions (``no_os_mdelay``, ``no_os_udelay``), and
``yield`` does nothing. This lets threaded code compile and run unchanged on a
single-threaded target, executing cooperatively.

The trade-off is that a body which runs concurrently on POSIX or Zephyr runs
at the join point on bare metal, so the spawner is blocked while it runs. The
behavior is cooperative, not parallel; see :doc:`threading` for how the
runtime's ownership model is expressed on top of these primitives.

The same idea applies to the other primitives: the bare-metal ``Mutex<T>`` uses
real interrupt protection where the no-OS SDK provides it, and the bare-metal
``Semaphore`` is a binary semaphore whose ``take()`` ignores its timeout. The
exact behavior per platform is listed in
:doc:`../reference/platform-primitives`.

Platform Selection
------------------

The three facade types (``Thread``, ``Mutex<T>``, ``Semaphore``) each forward
to a per-platform base. The build selects the base through a
``DXRT_PLATFORM_*`` preprocessor macro. The facade header ``#include``\ s the
matching base. For ``Thread`` the bare-metal base is selected whenever
``DXRT_PLATFORM_NOOS`` is set; when no macro matches, the header falls back to
a no-op implementation with a ``#warning``:

.. mermaid::

   flowchart LR
      App["core code includes<br/>core/thread.hpp"]
      Sel{"DXRT_PLATFORM_*"}
      Z["core/zephyr/<br/>thread_base.hpp<br/>k_thread"]
      P["core/posix/<br/>thread_base.hpp<br/>pthread"]
      B["core/noos/<br/>thread_base.hpp<br/>no_os_mdelay"]
      N["core/thread_base.hpp<br/>no-op base"]

      App --> Sel
      Sel -->|"DXRT_PLATFORM_ZEPHYR"| Z
      Sel -->|"DXRT_PLATFORM_POSIX"| P
      Sel -->|"DXRT_PLATFORM_NOOS"| B
      Sel -->|"else"| N

      style App fill:#90EE90,stroke:#333,color:#000
      style Sel fill:#FFE4B5,stroke:#333,color:#000
      style Z fill:#87CEEB,stroke:#333,color:#000
      style P fill:#87CEEB,stroke:#333,color:#000
      style B fill:#87CEEB,stroke:#333,color:#000
      style N fill:#87CEEB,stroke:#333,color:#000

``mutex.hpp`` and ``semaphore.hpp`` use the same pattern, with one difference:
the bare-metal versions are only selected when both ``DXRT_PLATFORM_NOOS`` is
set *and* the no-OS SDK header is available
(``__has_include(<no_os_mutex.h>)``, ``__has_include(<no_os_semaphore.h>)``);
otherwise they too fall back to the no-op base.

The ``DXRT_PLATFORM_*`` macros are not set by hand --- they are generated from
the CMake cache variable ``DXRT_PLATFORM`` (constrained to
``zephyr | bm | posix | noos``), which the build presets set per target. That
one variable both emits the selector macro the facades read and chooses which
``lib/platforms/<platform>/`` subdirectory is configured, so picking a platform
is a single build-time choice.

Related
-------

* :doc:`../reference/platform-primitives`: the facade APIs and the
  per-platform behavior tables.
* :doc:`threading`: the ownership model that keeps node code independent of
  the thread primitives.
* :doc:`repository-layout`: where platform code lives in the source tree.
* :doc:`../developer-guide/framework-development`: contributor build
  instructions.
