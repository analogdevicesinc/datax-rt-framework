.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

No-OS Acquisition Demo
======================

.. description::

   Build and flash a bare-metal ADC acquisition pipeline with an IIO server on
   the APARD32690 board and confirm that it starts.

What You Will Build
-------------------

.. role:: board-color
   :class: host-color-swatch controller-color

.. role:: client-color
   :class: host-color-swatch worker1-color

This demo combines AD7124 acquisition, gain processing, and an Industrial I/O
(IIO) server on the APARD32690 board's Cortex-M4. One cooperative loop polls
both the pipeline manager and the IIO server; there is no operating-system
thread scheduler. In this tutorial, build and flash the firmware, then confirm
that it starts its polling loop on the board.

.. mermaid::

   flowchart LR
       adc("AD7124") --> gain("Gain: 2")
       gain --> sink("IIO sink")
       sink --> server("IIO server")
       server <--> client("Host IIO client")
       classDef board fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       class adc,gain,sink,server board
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
   * - Host IIO client
     - :client-color:`■`

The band-pass filter and counter are registered alternatives, not part of the
active acquisition chain.

Before You Begin
----------------

* An activated workspace, as described in `Activate the Workspace`_.
* An APARD32690/MAX32690 board with an AD7124 connected.
* A CMSIS-DAP debug probe and USB connections for console and IIO access.
* A libiio client such as ``iio_info`` on the host.

Flash and Check the Firmware
----------------------------

Follow the numbered sequence to flash the firmware and observe its startup:

#. **Build and flash the firmware.**

   With the board and debug probe connected, run the workspace target:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" no_os_demo

   .. tip::

      To list all available targets for this example, run:

      .. shell::

         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" no_os_demo-help

   The target configures and builds the firmware under
   ``$DATAX_RT_FRAMEWORK_ROOT/build/no-os-demo``, verifies the resulting ELF,
   and resets the board. No separate pre-flash step is required by this board
   integration.

   .. note::

      If configuration reports that OpenOCD was not found and skips flash
      target setup, correct the workspace's Zephyr SDK host-tool setup and
      configure again. A successful compilation alone does not mean the board
      was flashed.

.. collapsible:: Advanced: Build and flash with CMake directly

   From the example directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/no_os_demo"
      $cmake -S . -B build
      $cmake --build build
      $cmake --build build --target dxrt_flash

#. **Check that the application starts.**

   You see:

   .. code-block:: text

      No-OS Demo started. Polling pipeline manager...

   This line appears on the board console at the default log level. Log
   prefixes and earlier initialization messages can vary. The active
   chain requests two ADC channels at a sampling-rate parameter of ``9600``,
   buffers of ``256``, and a linear gain of ``2``.

   This startup message confirms that the firmware reached its polling loop;
   it does not validate ADC samples.

#. **Inspect the IIO context.**

   The board exposes its IIO UART over USB CDC ACM. Find the serial device and
   pass it to libiio; replace ``/dev/ttyACM0`` if your operating system shows a
   different path:

   .. shell::

      $ls /dev/ttyACM*
      $iio_info -u "serial:/dev/ttyACM0,57600,8n1"

   The client should enumerate the IIO context and its pipeline devices. This
   confirms that the host can communicate with the server; it does not prove
   numerical correctness of the ADC samples. See the `IIO demo`_ for the
   Zephyr version of this client workflow.

   The firmware continues polling until reset or power-off. Ctrl+C in a host
   terminal does not stop it.

What You Built
--------------

You built and flashed bare-metal firmware that runs an AD7124 acquisition
chain and an IIO server in one cooperative loop, and you checked that it starts
and that a libiio client can reach it. The check confirms startup but does not
prove that the ADC is producing valid samples.

Code Walkthrough
----------------

This optional walkthrough preserves the details behind the tutorial.

Build Configuration: |CMakeLists.txt|
******************************************************************************

|CMakeLists.txt| selects the bare-metal platform and native board integration
before framework initialization:

.. code-block:: cmake

   set(DXRT_PLATFORM "noos" CACHE STRING "Framework platform layer")
   set(DXRT_TARGET "apard32690/max32690/m4" CACHE STRING "Target board/SoC/subsystem")
   set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
   find_package(DataxRtFramework 0.4.0 REQUIRED)
   project(no_os_demo LANGUAGES C CXX ASM)

The framework selects the cross-toolchain before ``project()`` enables C, C++,
and assembly. Status messages show the selected platform, target, and no-OS
root. The executable links the modules used by its factory:

.. code-block:: cmake

   add_executable(no_os_demo
       src/main.cpp
   )

   target_link_libraries(no_os_demo PRIVATE
       dxrt_core
       dxrt::gain
       dxrt::ad7124
       dxrt::bpf
       dxrt::iio
       dxrt::iio_sink
       dxrt::counter
   )

Board drivers, console integration, and flashing remain framework-owned.
This example has no application Kconfig file. |CMakePresets.json| is a
developer convenience, not a prerequisite for the commands above.

.. collapsible:: Advanced: Enable debug logging

   For a direct CMake build, configure with
   ``cmake -S . -B build -DDXRT_LOG_LEVEL=4`` for debug messages. The default
   is ``3``. See the `logging guide`_ for the available levels.

Identifiers and Pipeline: |src/main.cpp|
******************************************************************************

|src/main.cpp| gives the acquisition source, gain, filter, sink, tap, and
counter distinct IDs:

.. code-block:: cpp

   enum NodeIds : NodeId
   {
       NodeAd7124 = 1,
       NodeGain = 2,
       NodeBpf = 3,
       NodeIioSink = 4,
       NodeIioTap = 5,
       NodeCounter = 6,
   };

Chain ``1`` uses only the ADC, gain, and sink. These parameters configure the
source and processing stage:

.. code-block:: cpp

   {.id = NodeAd7124,
    .parameters =
        {
            {.name = "buffer_size", .value = "256"},
            {.name = "num_channels", .value = "2"},
            {.name = "sampling_rate", .value = "9600"},
        }},
   {.id = NodeGain,
    .parameters =
        {
            {.name = "scale_linear", .value = "2"},
        }},

``NodeIioSink`` follows the gain. The band-pass filter entry is commented out
in the pipeline, so its registration does not enable filtering. Adapt the
pipeline parameters and active node list when changing the acquisition task.

Board Startup and Node Factory: |src/main.cpp|
******************************************************************************

Startup selects the MAX32690 internal oscillator, updates the core-clock
value, and initializes the console:

.. important::

   The clock, console, and ADC integration are MAX32690-specific.
   Changing ``DXRT_TARGET`` alone does not port this demo to another board.

.. code-block:: cpp

   MXC_SYS_Clock_Select(MXC_SYS_CLOCK_IPO);
   SystemCoreClockUpdate();
   init_console();

   IioServer* s_server = nullptr;

The factory registers ``AD7124Node``, ``GainNode``, ``BPFNode``, and
``CounterNode<uint32_t>``. The sink and tap use callbacks because they need
the IIO server, which is created after the pipeline manager:

.. code-block:: cpp

   .add(
       NodeIioSink,
       "IIO_SINK",
       [&s_server](NodeId id, atl::String name) {
           return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
       }
   )
   .add(NodeIioTap, "IIO_TAP", [&s_server](NodeId id, atl::String name) {
       return atl::make_unique<IIOSinkNode>(id, atl::move(name), s_server);
   });

Capturing the pointer by reference lets these callbacks see the assigned
server when the nodes are instantiated. Preserve the following creation
order when adapting this pattern:

.. code-block:: cpp

   auto pm = create_pipeline_manager(PIPELINE, atl::move(factory));
   auto iio = IioServer::create(*pm, PIPELINE);
   s_server = iio.get();

Lifecycle and Polling: |src/main.cpp|
******************************************************************************

The tap has a buffer-size parameter of ``256``. The application then prepares
and starts chain ``1``:

.. code-block:: cpp

   pm->init_tap(
       NodeIioTap,
       {ParameterValue{.name = atl::String(IIOSinkNode::PARAM_TAP_BUFFER_SIZE), .value = "256"}}
   );
   pm->set_state(ChainState::IDLE, atl::Some<ChainId>(1));
   pm->set_state(ChainState::RUNNING, atl::Some<ChainId>(1));

After ten initial manager polls, it initializes the IIO interface and enters
the permanent service loop:

.. code-block:: cpp

   iio->init_iio();

   DXRT_LOG_INF("No-OS Demo started. Polling pipeline manager...");

   while (true) {
       pm->poll();
       iio->run_iio_step();
   }

Both calls must remain serviced: polling advances processing while the IIO
step handles client communication. The demo has no graceful shutdown path or
automatic numerical comparison.

Next Steps
----------

* `IIO demo`_ is the next tutorial: inspect pipeline chains served over IIO
  from Zephyr.
* `Add and Configure Logging`_ explains log levels and module names.
* `IIO component reference`_ describes the IIO server and sink nodes.
* `Platform Abstraction`_ explains the platform layer this build selects.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them; `Build an Example
  Outside the Framework`_ covers building a copy.

.. source-link-targets

.. _Workspace Commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _Activate the Workspace: ../../targets/datax-rt-framework/doc/activate-workspace.rst
.. _IIO component reference: ../../doc/api/components/iio.rst
.. _IIO demo: ../iio_demo/README.rst
.. _Add and Configure Logging: ../../doc/user-guide/configure-logging.rst
.. _Platform Abstraction: ../../doc/explanation/platform-abstraction.rst
.. _Build an Example Outside the Framework: ../../doc/user-guide/build-an-example-outside-the-framework.rst

.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |src/main.cpp| replace:: `src/main.cpp <src/main.cpp>`__
.. |CMakePresets.json| replace:: `CMakePresets.json <CMakePresets.json>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
.. _logging guide: ../../doc/user-guide/configure-logging.rst
