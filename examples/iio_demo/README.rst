.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

IIO Pipeline on Zephyr
======================

.. description::

   Flash a Zephyr pipeline on the APARD32690 board and inspect its two chains
   through the framework's IIO server with a libiio client.

What You Will Build
-------------------

.. role:: board-color
   :class: host-color-swatch controller-color

.. role:: client-color
   :class: host-color-swatch worker1-color

This example exposes two processing chains through the framework's IIO server.
It demonstrates node registration, a consuming sink, and IIO access to a
running pipeline on a single Zephyr target, the APARD32690's MAX32690.
In this tutorial, flash the board and use ``iio_info`` to confirm that the
server exposes its pipeline devices.

.. mermaid::

   flowchart LR
       counter1["Counter"] --> gain1["Gain"] --> sink["Null sink"]
       counter2["Counter"] --> gain2["Gain"] --> gain3["Gain"] --> iio["IIO sink"]
       client["libiio client"] <--> server["IIO server"]
       server <--> iio
       classDef board fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       class counter1,gain1,sink,counter2,gain2,gain3,iio,server board
       class client host
       linkStyle default stroke:#64748b,stroke-width:2px

.. list-table:: Legend
   :class: host-color-legend
   :header-rows: 1
   :widths: 75 25
   :align: center
   :width: 50%

   * - Role
     - Color
   * - APARD32690 board
     - :board-color:`■`
   * - Host libiio client
     - :client-color:`■`

The chains have IDs ``1`` and ``2``.

Before You Begin
----------------

* An activated workspace, as described in `Activate the Workspace`_.
* An APARD32690/MAX32690 board with an AD7124 connected.
* A CMSIS-DAP debug probe and a USB connection for IIO access.
* A libiio client such as ``iio_info`` to inspect the IIO context.

Flash and Inspect the Board
---------------------------

Follow the numbered sequence to start the board and inspect its IIO context:

#. **Build and flash the firmware.**

   With the board and debug probe connected, run the workspace target:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" iio_demo

   .. tip::

      To list all available targets for this example, run:

      .. shell::

         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" iio_demo-help

   Flashing loads the Zephyr image and resets the board. The board integration
   needs no separate preparation step. No preset is required.

.. collapsible:: Advanced: Build and flash with CMake directly

   From the example directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/iio_demo"
      $cmake -S . -B build
      $cmake --build build
      $cmake --build build --target dxrt_flash

#. **Connect to the IIO server.**

   The console logs ``STARTING`` followed by the configured board target.
   Once the board enumerates as a USB CDC ACM serial device, find its device
   path and pass it to libiio. Replace ``/dev/ttyACM0`` below if your operating
   system shows a different path:

   .. shell::

      $ls /dev/ttyACM*
      $iio_info -u "serial:/dev/ttyACM0,115200,8n1"

   You see an IIO context and its pipeline devices enumerated.
   Failure to connect is not evidence that the image failed to build: check
   that the image was flashed and that the CDC ACM device is present.

   The application polls continuously; it does not exit after processing a
   fixed number of samples. Halt it with a debugger or disconnect power;
   resetting starts the firmware again. Ctrl+C in a host terminal does not
   stop the board.

   .. note::

      Context enumeration confirms connectivity, not numerical validation of
      every sample. Exact client output depends on the libiio version.

What You Built
--------------

You flashed a Zephyr image that runs two processing chains and an IIO server,
and you listed its IIO context from a host libiio client. Context enumeration
confirms connectivity but not sample accuracy.

Code Walkthrough
----------------

This optional walkthrough preserves the details behind the tutorial.

Build Configuration: CMakeLists.txt
***********************************

|CMakeLists.txt| provides platform and target defaults before initializing the
framework:

.. code-block:: cmake

   set(DXRT_PLATFORM "zephyr" CACHE STRING "Framework platform layer")
   set(DXRT_TARGET "apard32690/max32690/m4" CACHE STRING "Target board/SoC/subsystem")
   set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
   find_package(DataxRtFramework 0.4.0 REQUIRED)

The framework prepares Zephyr before ``project()``; Zephyr supplies the ``app``
target, to which the example adds its source and the counter, gain, and IIO
modules.

Identifiers and Chains: src/main.cpp
************************************

|src/main.cpp| defines stable node IDs and a ``PIPELINE`` containing two
chains.
Chain 1 consumes counter samples through one gain and a null sink. Chain 2
adds a second gain and ends at an IIO sink. The shared counter and first gain
IDs are reused across the chain definitions.

The factory maps those IDs to implementations:

.. code-block:: cpp

   auto factory = NodeFactory()
                      .add<CounterNode<uint32_t>>(NodeCounter, "COUNTER")
                      .add<GainNode>(NodeGain1, "GAIN")
                      .add<GainNode>(NodeGain2, "GAIN")
                      .add<NullSinkNode>(NodeEnd, "CONSUMER")

The following registrations construct IIO sink, tap, and source nodes with
access to the server pointer. The source node is registered but is not part
of either active chain; the tap is initialized separately.

Server and Lifecycle
********************

The manager is created before the server, which is then supplied to the
registered IIO node constructors:

.. code-block:: cpp

   auto pm = create_pipeline_manager(PIPELINE, atl::move(factory));
   auto iio = IioServer::create(*pm, PIPELINE);
   s_server = iio.get();

The application initializes the tap with a ``1024`` buffer-size parameter,
requests the idle state, and starts both chains:

.. code-block:: cpp

   pm->set_state(ChainState::IDLE);
   pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(1));
   pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(2));

After 100 initialization polls, it calls ``init_iio()``. The continuous loop
services both pipeline work and IIO requests:

.. code-block:: cpp

   while (true) {
       pm->poll();
       iio->run_iio_step();
       Thread::sleep_us(10);
   }

There is no application-owned shutdown sequence. Adapt the chain definitions,
node parameters, and factory registrations for your application; reuse the
framework's manager and server implementation.

Consuming Samples: src/null_sink_node.hpp
*****************************************

|src/null_sink_node.hpp| implements the example-owned sink. Configuration
stores its input buffer and leaves no output. Polling releases each filled
input so upstream nodes can produce another block:

.. code-block:: cpp

   if (!m_input->is_filled()) {
       return;
   }
   m_input->mark_empty();

Configuration and Board Assets
******************************

|prj.conf| supplies the common C/C++ runtime, memory, threading, and logging
configuration. |boards/| contains the MAX32690 configuration and devicetree
overlay. The overlay selects USB CDC ACM for IIO and configures the board's
AD7124 integration.

These files must accompany the application when it is copied.
``CMakePresets.json`` is for developer/CI builds only and is not part of the
tutorial's build path.

.. collapsible:: Advanced: Adjust logging

   ``DXRT_LOG_LEVEL`` is an optional cache setting in the range ``0-4``,
   defaulting to ``3`` (informational). For debug logging in a direct CMake
   build, use a fresh build directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/iio_demo"
      $cmake -S . -B build-debug -DDXRT_LOG_LEVEL=4
      $cmake --build build-debug

   See the `logging guide`_ for the levels and their behavior.

Next Steps
----------

* `E8 M55 chain`_ is the next tutorial: run a pipeline across two Cortex-M55
  cores.
* `Control a Pipeline from the Zephyr Shell`_ lists chains, sets their state,
  and inspects nodes from the console without rebuilding.
* `IIO component reference`_ describes the IIO server and sink nodes.
* `Pipeline Architecture`_ explains how the manager coordinates chains.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them; `Build an Example
  Outside the Framework`_ covers building a copy.

.. source-link-targets

.. _Workspace Commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _Activate the Workspace: ../../targets/datax-rt-framework/doc/activate-workspace.rst
.. _IIO component reference: ../../doc/api/components/iio.rst
.. _E8 M55 chain: ../e8_m55_chain/README.rst
.. _Control a Pipeline from the Zephyr Shell: ../../doc/user-guide/pipeline-shell.rst
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _Build an Example Outside the Framework: ../../doc/user-guide/build-an-example-outside-the-framework.rst

.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |src/main.cpp| replace:: `src/main.cpp <src/main.cpp>`__
.. |src/null_sink_node.hpp| replace:: `src/null_sink_node.hpp <src/null_sink_node.hpp>`__
.. |prj.conf| replace:: `prj.conf <prj.conf>`__
.. |boards/| replace:: `boards/ <boards/>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
.. _logging guide: ../../doc/user-guide/configure-logging.rst
