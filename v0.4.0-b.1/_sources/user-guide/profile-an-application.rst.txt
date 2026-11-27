.. doc-type: how-to; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-profile-an-application:

Profile an Application
======================

.. description::

   Build an application with profiling enabled, capture a trace from the
   board's UART, convert it, and open it in Perfetto.

This guide is for application developers who build an application with
profiling enabled, capture a trace from the board's UART, and open it in
Perfetto. Profiling needs no application code changes — the framework
instruments itself. For build flags, trace track layouts and the API, see
:doc:`../reference/profiling`.

Prerequisites
-------------

* A Zephyr or bare-metal (noos/bm) target. Profiling is not supported on the
  POSIX platform: enabling ``-DDXRT_WITH_PROFILING=ON`` together with
  ``-DDXRT_PLATFORM=posix`` aborts the configure step with a fatal error.
* A dedicated UART connected to the host.
* An activated workspace (see :doc:`/user-guide/workspace/activate-workspace`),
  which sets :envvar:`DATAX_RT_FRAMEWORK_ROOT` and the CMake search path. The
  commands below use ``$DATAX_RT_FRAMEWORK_ROOT/examples/iio_demo`` as the
  application; use your own application directory instead.

Steps
-----

Build with Profiling Enabled
****************************

#. Configure with profiling enabled. CTF binary is recommended: it is
   significantly smaller, produces structured output, and is required for
   ``ctf_to_tef.py``.

   .. tab-set::

      .. tab-item:: Preset

         The ``iio_demo`` example has a profiling preset that sets the Zephyr
         platform, the ``apard32690/max32690/m4`` target, and both profiling
         flags. Run it from the example directory:

         .. shell::

            $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/iio_demo"
            $cmake --preset maxim-iio-demo-profiling

      .. tab-item:: Manual flags

         Pass the platform, the target, and the profiling flags yourself. For a
         bare-metal target, use ``-DDXRT_PLATFORM=bm``:

         .. shell::

            $cmake -S "$DATAX_RT_FRAMEWORK_ROOT/examples/iio_demo" \
                -B build/profiling \
                -DDXRT_PLATFORM=zephyr \
                -DDXRT_TARGET=apard32690/max32690/m4 \
                -DDXRT_WITH_PROFILING=ON \
                -DDXRT_PROFILING_CTF=ON

#. Select the tracing UART for your platform.

   .. tab-set::

      .. tab-item:: Zephyr

         The board overlay must expose a ``zephyr,tracing-uart`` chosen node:

         .. code-block:: dts

            / {
                chosen {
                    zephyr,tracing-uart = &uart0;
                };
            };

      .. tab-item:: Bare-metal

         Add ``-DDXRT_PROFILING_BM_UART_ID=<n>`` to the configure command of
         step 1 (default 0), and configure again.

#. Build the application, then flash it.

   .. tab-set::

      .. tab-item:: Preset

         In the example directory from step 1:

         .. shell::

            $cmake --build --preset maxim-iio-demo-profiling
            $cmake --build "$DATAX_RT_FRAMEWORK_ROOT/build/maxim-iio-demo-profiling" --target dxrt_flash

      .. tab-item:: Manual flags

         In the directory where you ran step 1:

         .. shell::

            $cmake --build build/profiling
            $cmake --build build/profiling --target dxrt_flash

   Not every target defines ``dxrt_flash``; flash with your board's tool when
   it is missing.

Capture a Trace
***************

.. warning::

   Name records are emitted once at startup. Start ``capture.py`` **before**
   powering or resetting the board — if capture begins after boot, the converter
   cannot resolve trace IDs and the output will be empty. Other capture tools
   (e.g. ``picocom``) can be used in plaintext mode but may produce corrupted
   or incompatible output in CTF binary mode.

#. Start the capture, then power or reset the board:

   .. shell::

      $python3 "$DATAX_RT_FRAMEWORK_ROOT/tools/profiling/capture.py" /dev/ttyACM0 trace.bin --duration 30

#. Convert the capture to Chrome Trace JSON:

   .. shell::

      $python3 "$DATAX_RT_FRAMEWORK_ROOT/tools/profiling/ctf_to_tef.py" trace.bin -o trace.json

#. Open ``trace.json`` in `Perfetto <https://ui.perfetto.dev>`_.

Reduce Trace Volume
*******************

To trace only every Nth poll, configure with
``-DDXRT_PROFILING_SAMPLE_EVERY_N=N``. Using ``0`` disables trace records while
heap and stack snapshots still fire.

Verify
------

``capture.py`` prints ``Capturing <port> @ <baud> → trace.bin`` when it
starts and ``Captured <n> bytes in <t>s`` when it stops. ``ctf_to_tef.py``
prints ``Written <n> events to trace.json``. In Perfetto you see:

* The Pipeline track (pid 0) with one duration event per named scope, and node
  names as nested rows inside ``poll:C1.S0``.
* Gap annotations on a poll row for idle periods longer than 5 ms.
* The Heap (pid 1) and Stack (pid 2) counter tracks.

The meaning of each track is in :ref:`profiling-trace-tracks`.

Next Steps
----------

* :doc:`../reference/profiling`: build flags, trace tracks, and the profiling
  API.
* :doc:`configure-logging`: use logs when a trace is more than you need.
