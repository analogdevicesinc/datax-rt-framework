.. doc-type: reference; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _profiling-reference:

Profiling
=========

.. description::

   The features, CMake build flags, trace track layout, tools, and C++ API of
   the build-time-optional profiling module.

Lookup facts for application developers about the profiling module
(``lib/modules/profiling/``): features,
CMake build flags, trace track layout and the C++ API. The module is a
build-time-optional instrumentation subsystem for the signal chain pipeline.
When disabled all macros compile to ``do {} while(0)`` — zero code size and zero
runtime cost. When enabled it captures per-node execution timing, heap usage,
and stack usage and streams them over a dedicated UART in either **plaintext**
or compact **CTF binary** format. For task steps, see
:doc:`../user-guide/profile-an-application`.

Features
--------

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Feature
     - Description
   * - Timing
     - Per-node and per-segment RAII scope traces, microsecond resolution
   * - Heap snapshots
     - Periodic ``mallinfo`` / Zephyr heap stats sampled over UART
   * - Stack snapshots
     - Per-thread (Zephyr) or main-stack (bare-metal) usage
   * - CTF binary
     - Compact 10-byte records; required for ``ctf_to_tef.py`` and Perfetto
   * - Zero-cost when off
     - All macros are no-ops when ``DXRT_PROFILING_ENABLED`` is not defined

Supported platforms: **Zephyr** and **bare-metal (noos/bm)**. The POSIX platform
is not supported; combining ``-DDXRT_WITH_PROFILING=ON`` with
``-DDXRT_PLATFORM=posix`` aborts configuration with a fatal error.

Build Flags
-----------

.. list-table::
   :header-rows: 1
   :widths: 35 10 55

   * - CMake flag
     - Default
     - Effect
   * - ``-DDXRT_WITH_PROFILING=ON``
     - OFF
     - Enables the profiling module
   * - ``-DDXRT_PROFILING_CTF=ON``
     - OFF
     - Uses compact binary CTF format instead of plaintext
   * - ``-DDXRT_PROFILING_PEERS="core0;core1"``
     - Unset
     - Multi-core UART turn guard: the subsystems that share the trace UART,
       in turn order. The same value goes to every core's build, and the
       build's own subsystem must be in the list or configuration stops.
       CMake derives the peer count and this core's rank from it.

``DXRT_PROFILING_SAMPLE_EVERY_N`` and ``DXRT_PROFILING_BM_UART_ID`` are
preprocessor defines, not CMake options. Pass them as compile definitions, for
example ``-DCMAKE_CXX_FLAGS="-DDXRT_PROFILING_SAMPLE_EVERY_N=4"`` or
``target_compile_definitions()``:

* ``DXRT_PROFILING_SAMPLE_EVERY_N`` (default ``1``) traces every Nth poll;
  ``0`` disables trace records (snapshots still fire).
* ``DXRT_PROFILING_BM_UART_ID`` (default ``0``) is the UART that bare-metal
  builds use for tracing output. CMake also reads it, from a variable, the
  cache, or the environment, to decide whether to wrap ``printf`` when CTF
  tracing owns UART 0.

Zephyr does not use ``DXRT_PROFILING_BM_UART_ID``; the UART is the
``zephyr,tracing-uart`` chosen node in the board's device tree overlay.

.. _profiling-trace-tracks:

Trace Tracks
------------

The tracks in the Chrome Trace JSON produced by ``ctf_to_tef.py``:

.. list-table::
   :header-rows: 1
   :widths: 15 10 75

   * - Track
     - pid
     - Content
   * - Pipeline
     - 0
     - Duration event per named scope. ``poll:C1.S0`` is the outermost segment;
       node names appear as nested rows inside it.
   * - Heap
     - 1
     - Counter: allocated bytes per heap, sampled every ~1 s.
   * - Stack
     - 2
     - Counter: used bytes per thread stack (Zephyr) or main stack (bare-metal),
       sampled every ~1 s.

Gap annotations on each poll row mark idle periods longer than 5 ms, labelled
``"Non-framework CPU time X ms"``.

Tools
-----

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Tool
     - Purpose
   * - ``tools/profiling/capture.py <port> <file> [--duration N]``
     - Captures the UART stream to a file
   * - ``tools/profiling/ctf_to_tef.py <in> -o <out.json>``
     - Converts a CTF capture to Chrome Trace JSON for Perfetto

API
---

.. doxygenfile:: profiling.hpp
   :project: profiling

Related
-------

* :doc:`../user-guide/profile-an-application`: the steps to capture and read a
  trace.
* :doc:`signal-chain-api`: the node lifecycle that the timing scopes
  measure.
