.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Conv1D External Node
====================

.. description::

   Run a generated convolution as an external node on the host and compare its
   output with a stored PyTorch reference.

What You Will Build
-------------------

.. role:: local-color
   :class: host-color-swatch controller-color

This example wraps a generated one-dimensional convolution in an
``ExternalNode<float>``. A counter supplies a ramp, the generated C algorithm
produces eight output channels, and a capture node checks one channel against
a stored PyTorch reference. On the host everything runs in one Linux process.
The Zephyr presets build it for one Cortex-M55 core: the Alif E8 HE core, or
QEMU's AN547, which runs it. Follow the host path first; a successful run
prints ``PASS`` after comparing 256 samples in channel 7.

.. mermaid::

   flowchart LR
       ramp("Counter: ramp") --> conv("ExternalNode: Conv1D")
       conv --> capture("Capture channel 7")
       capture --> check("Compare with reference")
       classDef local fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       class ramp,conv,capture,check local
       linkStyle default stroke:#64748b,stroke-width:2px

.. list-table:: Legend
   :class: host-color-legend
   :header-rows: 1
   :widths: 75 25
   :align: center
   :width: 50%

   * - Role
     - Color
   * - Linux host
     - :local-color:`■`

Before You Begin
----------------

* An activated workspace, as described in `Activate the Workspace`_,
  configured with the Code in Motion target integration.
* For the Zephyr presets, the Zephyr workspace and SDK of the same integration.

Build and Run on the Host
-------------------------

Follow the numbered sequence to run the host build and check its numerical
result:

#. **Build and run on the host.**

   From any directory in the activated workspace, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" conv1d_node

   .. tip::

      To list all available targets for this example, run:

      .. shell::

         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" conv1d_node-help

   The application runs the same reference check as CTest and CI's
   ``host-conv1d-node`` workflow preset. It fails when the output does not
   match ``golden.h``.

#. **Check the reference comparison.**

   You see:

   .. code-block:: text

      [INF][ExternalNode] ExternalNode: Descriptor set: CONV1D (id=1, inputs=1, outputs=8, elem_size=4, params=0)
      [INF][chain_seg] create: [C0/LOCAL/S0] LOADED with 3 nodes
      [INF][chain_seg] set_state_logged: [C0/LOCAL/S0] IDLE
      [INF][chain_seg] set_state_logged: [C0/LOCAL/S0] PAUSED
      [INF][chain_seg] set_state_logged: [C0/LOCAL/S0] RUNNING
      PASS: channel 7, 256 samples, worst 1.00 ulps

.. collapsible:: Advanced: Build and run with CMake directly

   From the example directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/conv1d_node"
      $cmake -S . -B build
      $cmake --build build
      $./build/app

   The same numerical check is available through ``ctest``:

   .. shell::

      $ctest --test-dir build --output-on-failure --no-tests=error

   Success requires all 256 samples to be captured and the worst normalized
   error to be at most ``4.0``. The application exits with status zero on
   success or prints ``FAIL`` and exits with status one on failure.

   .. note::

      The comparison covers only channel 7, not all eight output channels. The
      printed ``ulps`` value uses the normalization described in the Code
      Walkthrough below; it is not a bit-distance measurement between
      floating-point representations.

What You Built
--------------

You ran a generated convolution as an ``ExternalNode`` in a host pipeline and
checked 256 samples of channel 7 against a PyTorch reference. The tutorial is
complete when the application prints ``PASS`` and exits with status zero.

Code Walkthrough
----------------

This optional walkthrough explains the build, the algorithm interface, and the
generated files behind the result.

Build Configuration: CMakeLists.txt
***********************************

|CMakeLists.txt| provides native defaults before loading the framework:

.. code-block:: cmake

   set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
   set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")
   set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
   find_package(DataxRtFramework 0.4.0 REQUIRED)

   project(conv1d_node LANGUAGES CXX C)

The project enables C for the emitted algorithm and C++ for the pipeline.
The application-owned generated module is registered separately:

.. code-block:: cmake

   register_module(
       NAME mosaic_conv1d
       SOURCES
           ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he/rtss_he.c
       HEADERS
           ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he/rtss_he.h
       MODULE_DEPENDENCIES
           external_node
   )

   # Zephyr creates the app target itself
   if(DXRT_PLATFORM STREQUAL "zephyr")
       target_sources(app PRIVATE main.cpp)
   else()
       add_executable(app main.cpp)
       enable_testing()
       add_test(NAME conv1d_golden COMMAND app)
   endif()

   target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/mosaic/rtss_he)

   target_link_libraries(app PRIVATE
       dxrt::counter
       dxrt::external_node
       dxrt::mosaic_conv1d
   )

Registration compiles the generated C code as a framework module. The private
include path lets the application use its generated header. The POSIX build needs no
Kconfig file; the Zephyr builds use ``prj.conf`` and ``boards/``.

.. tip::

   Configure with ``cmake -S . -B build -DDXRT_LOG_LEVEL=4`` for debug messages.
   The default is ``3``. See the `logging guide`_ for the available levels.

Algorithm Interface: main.cpp
*****************************

|main.cpp| defines one local host and three node IDs: ``NodeRamp``,
``NodeConv``, and ``NodeCapture``. The algorithm descriptor connects the
generated functions and buffers to ``ExternalNode``:

.. code-block:: cpp

   static AlgorithmDescriptor conv_desc{
       .initialize = rtss_he_initialize,
       .step = rtss_he_step,
       .terminate = rtss_he_terminate,
       .ext_inputs = conv1d_in,
       .ext_outputs = conv1d_out,
       .num_inputs = CONV1D_NUM_INPUTS,
       .num_outputs = CONV1D_NUM_OUTPUTS,
       .element_size = CONV1D_IN_ELEMENT_SIZE,
       .in_block = CONV1D_IN_BLOCK,
       .out_block = CONV1D_OUT_BLOCK,
       .params = nullptr,
       .num_params = 0,
   };

The generated header supplies the dimensions: one input channel, eight output
channels, and 256 elements per channel. When adapting this example, keep the
descriptor consistent with the generated interface, not with guessed sizes.

Pipeline and Capture: main.cpp
******************************

The chain orders the ramp, convolution, and capture nodes on ``HostLocal``:

.. code-block:: cpp

   .nodes = {
       {.id = NodeRamp, .host = HostLocal, .parameters = {
           {.name = "min_value", .value = "0"},
           {.name = "max_value", .value = GOLDEN_RAMP_MAX},
           {.name = "num_samples", .value = XSTR(CONV1D_IN_BLOCK)},
       }},
       {.id = NodeConv, .host = HostLocal, .parameters = {}},
       {.id = NodeCapture, .host = HostLocal, .parameters = {}},
   },

The counter emits 256 floating-point samples from zero to 1024. The ``XSTR``
macro converts the generated block-size constant into a parameter string.
``CaptureNode::configure()`` retains its input buffer; ``poll()`` checks that
data and the selected channel exist before copying:

.. code-block:: cpp

   const uint32_t n = m_input->elements_per_channel() < GOLDEN_L_OUT
       ? m_input->elements_per_channel()
       : GOLDEN_L_OUT;
   auto ch = m_input->channel_begin<float>(GOLDEN_CHANNEL);
   for (uint32_t i = 0; i < n; ++i) {
       g_captured[i] = ch[i];
   }
   g_captured_n = n;
   m_input->mark_empty();

The copy is bounded by the reference length. Marking the buffer empty allows
upstream nodes to produce another block.

Execution and Result: main.cpp
******************************

The factory binds each ID to its implementation. The manager runs cooperatively,
without worker threads or a message link:

.. code-block:: cpp

   auto factory = NodeFactory()
                      .add<CounterNode<float>>(NodeRamp, "RAMP")
                      .add<ExternalNode<float>>(NodeConv, "CONV1D", conv_desc)
                      .add<CaptureNode>(NodeCapture, "CAPTURE");
   auto pm = create_pipeline_manager(pipeline, atl::move(factory));
   pm->set_state(ChainState::RUNNING);
   for (int i = 0; i < 8; ++i) {
       pm->poll();
   }

Compile-time assertions require the reference length and channel to fit the
generated output. The comparison normalizes each absolute error by
``max(abs(expected), 1) * FLT_EPSILON`` and retains the worst value:

.. code-block:: cpp

   const bool pass = g_captured_n == GOLDEN_L_OUT && worst <= 4.0f;
   printf(
       "%s: channel %d, %d samples, worst %.2f ulps\n",
       pass ? "PASS" : "FAIL",
       GOLDEN_CHANNEL,
       GOLDEN_L_OUT,
       static_cast<double>(worst)
   );
   return pass ? 0 : 1;

There is no background run loop to stop; the process exits after this check.

Generated Algorithm and Reference Files
***************************************

* |Generated C implementation|: convolution code, fixed weights and bias,
  input/output storage, and initialize/step/terminate entry points. It was
  emitted with ``mosaic-opt --arch=e8 --default --emit=c -o mosaic`` from
  the MLIR of a one-layer PyTorch Conv1D model whose weights are seeded
  like those in ``gen_golden.py``.
* |Generated header|: declares that interface and its shape constants. The
  ``rtss_he`` names are the E8 core the C is generated for, RTSS-HE; this
  example compiles the C implementation for the Linux host and for the M55.
* |Generated YAML|: describes the same external-node interface for code
  generation. This hand-written application uses the descriptor above instead;
  its build does not consume the YAML.
* |golden.h| stores ``GOLDEN_CHANNEL=7``, ``GOLDEN_L_OUT=256``, the ramp
  maximum, and the expected samples. Do not edit the generated values by hand.
* |gen_golden.py| regenerates that header using PyTorch. Its model setup is:

  .. code-block:: python

     C_IN, C_OUT, L_IN, K, PAD = 1, 8, 256, 3, 1
     GOLDEN_CH = C_OUT - 1
     RAMP_MAX = 1024

     torch.manual_seed(0)
     conv = nn.Conv1d(C_IN, C_OUT, K, padding=PAD)

  The script reproduces the counter's ramp arithmetic, evaluates channel 7
  without gradients, and writes the result beside itself.

Regenerate the Reference
************************

Regenerating the reference requires an existing Python environment with
PyTorch. From the example directory, run:

.. shell::

   $python gen_golden.py

.. important::

   Regenerate the algorithm and reference from matching model parameters,
   weights, and input arithmetic. Regenerating only the reference for a changed
   model does not update the checked-in C implementation.

.. collapsible:: Advanced: Run on a Cortex-M55

   This path is separate from the host tutorial. ``he-conv1d-node`` builds for
   the Alif E8 DevKit HE core. ``an547-conv1d-node`` builds for QEMU's
   Corstone-300 AN547, one M55 with Helium, and runs there:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/conv1d_node"
      $cmake --workflow --preset an547-conv1d-node
      $cmake --build "$DATAX_RT_FRAMEWORK_ROOT/build/an547-conv1d-node" --target run

   QEMU prints the same ``PASS`` line as the host build and keeps running; quit
   with ``Ctrl+A`` then ``X``. The AN547 preset keeps the E8 HE target and
   overrides only ``BOARD``, so DataX warns that the board differs.

   The E8 image logs through SEGGER RTT. It has been built, not run on a board.
   ``prj.conf`` holds what both boards share; ``boards/`` holds the E8's RTT
   console and ITCM load address.

Next Steps
----------

* `Build Your First External Package`_ is the next tutorial: build and run a
  starter package with CMake.
* `Integrate an External Algorithm`_ shows how to wrap your own generated or
  hand-written algorithm.
* `External Node`_ lists the algorithm contract and its YAML parameters.
* `Pipeline Architecture`_ explains how the node participates in a chain.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them; `Build an Example
  Outside the Framework`_ covers building a copy.

.. source-link-targets

.. _workspace commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _activate the workspace: ../../doc/user-guide/workspace/activate-workspace.rst
.. _Integrate an External Algorithm: ../../doc/user-guide/external-algorithm.rst
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _Build Your First External Package: ../external_package/README.rst
.. _External Node: ../../doc/reference/external-node.rst
.. _Build an Example Outside the Framework: ../../doc/user-guide/build-an-example-outside-the-framework.rst

.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |main.cpp| replace:: `main.cpp <main.cpp>`__
.. |Generated C implementation| replace:: `Generated C implementation <mosaic/rtss_he/rtss_he.c>`__
.. |Generated header| replace:: `Generated header <mosaic/rtss_he/rtss_he.h>`__
.. |Generated YAML| replace:: `Generated YAML <mosaic/rtss_he/rtss_he.yaml>`__
.. |golden.h| replace:: `golden.h <golden.h>`__
.. |gen_golden.py| replace:: `gen_golden.py <gen_golden.py>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
.. _logging guide: ../../doc/user-guide/configure-logging.rst
