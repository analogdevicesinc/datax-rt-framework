.. doc-type: landing; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-diagnostics:

Logging and Profiling
=====================

.. description::

   Turn on logging and capture a profiling trace to see what your application
   is doing, and control a running pipeline from the shell.

For application developers and contributors. See what your application is
doing: turn on logging and capture a profiling trace, and control a running
pipeline. Levels, macros, and build
flags are in :doc:`../reference/logging` and :doc:`../reference/profiling`.

* :doc:`configure-logging`: add logging to a module and set its levels.
* :doc:`profile-an-application`: configure instrumentation and capture
  a trace.
* :doc:`pipeline-shell`: control chains, params, and taps from the Zephyr
  shell.

.. toctree::
   :maxdepth: 1
   :hidden:

   configure-logging
   profile-an-application
   pipeline-shell
