.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Host POSIX Pipeline
===================

.. description::

   Build and run a finite, simulated three-host pipeline on Linux and watch the
   controller switch between two signal chains.

.. role:: controller-color
   :class: host-color-swatch controller-color

.. role:: worker1-color
   :class: host-color-swatch worker1-color

.. role:: worker2-color
   :class: host-color-swatch worker2-color

What You Will Build
-------------------

This example demonstrates runtime chain switching across three simulated hosts
in a single Linux process. It connects a counter and gain nodes through an
in-process message link; no hardware or external package is required. Follow
the commands below to build and run it, then watch the controller unload and
reload two chains before the process exits.

.. mermaid::

   flowchart LR
       subgraph chain1["Chain 1"]
           direction LR
           c1_counter("Counter") --> c1_gain1("Gain")
           c1_gain1 --> c1_gain2("Gain")
           c1_gain2 --> c1_gain3("Gain")
           c1_gain3 --> c1_gain4("Gain")
       end

       classDef controller fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef worker1 fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       classDef worker2 fill:#ffedd5,stroke:#ea580c,color:#7c2d12,stroke-width:2px
       class c1_counter,c1_gain3 controller
       class c1_gain1,c1_gain2 worker1
       class c1_gain4 worker2
       style chain1 fill:#f8fafc,stroke:#94a3b8,stroke-width:1px,color:#334155
       linkStyle default stroke:#64748b,stroke-width:2px

.. mermaid::

   flowchart LR
       subgraph chain2["Chain 2"]
           direction LR
           c2_counter("Counter") --> c2_gain1("Gain")
           c2_gain1 --> c2_gain2("Gain")
       end

       classDef controller fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef worker1 fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       classDef worker2 fill:#ffedd5,stroke:#ea580c,color:#7c2d12,stroke-width:2px
       class c2_counter controller
       class c2_gain1 worker1
       class c2_gain2 worker2
       style chain2 fill:#f8fafc,stroke:#94a3b8,stroke-width:1px,color:#334155
       linkStyle default stroke:#64748b,stroke-width:2px

.. list-table:: Legend
   :class: host-color-legend
   :header-rows: 1
   :widths: 75 25
   :align: center
   :width: 50%

   * - Role
     - Color
   * - Controller
     - :controller-color:`■`
   * - Worker1
     - :worker1-color:`■`
   * - Worker2
     - :worker2-color:`■`

Controller, Worker1, and Worker2 are simulated hosts, not hardware requirements.
The application runs Chain 1, switches to Chain 2, then runs Chain 1 again.
The console reports chains by their zero-based IDs, so Chain 1 appears as
``Chain 0`` and Chain 2 as ``Chain 1``.

Before You Begin
----------------

* An activated workspace, as described in `Activate the Workspace`_.

Build and Run the Pipeline
--------------------------

Follow the numbered sequence to run the application and check its result:

#. **Build and run the example.**

   From any directory in the activated workspace, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" host_posix

   .. tip::

      To list all available targets for this example, run:

      .. shell::

         $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" host_posix-help

#. **Check the chain transitions.**

   Framework log messages can interleave because the simulated hosts run
   concurrently. You see this sequence among the logs:

   .. code-block:: text

      === Running Chain 0 ===
      === Running Chain 0 for 10 iterations ===
      === Unloading Chain 0 ===
      === Running Chain 1 ===
      === Running Chain 1 for 10 iterations ===
      === Unloading Chain 1 ===
      === Running Chain 0 ===
      === Running Chain 0 for 10 iterations ===
      === Unloading Chain 0 ===
      === All chain switching complete, shutting down ===
      Done!

   The diagram's Chain 1 and Chain 2 are printed as zero-based IDs ``0`` and
   ``1``. The three runs should appear in order: chain 0, chain 1, then chain 0
   again. The application shuts down its child hosts, joins their threads, and
   exits with status zero. There should be no ``ERROR: Unknown chain`` messages.

   .. note::

      These messages demonstrate lifecycle progression, not numerical
      correctness of every sample or real-time scheduling guarantees.

.. collapsible:: Advanced: Build and run with CMake directly

   From the example directory, configure the default host project, build it,
   and run the resulting executable:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/host_posix"
      $cmake -S . -B build
      $cmake --build build
      $./build/app

What You Built
--------------

You built and ran a simulated three-host pipeline in one Linux process. You
watched its controller run Chain 1, switch to Chain 2, and return to Chain 1.
The tutorial is complete when the application prints ``Done!`` and exits with
status zero.

Code Walkthrough
----------------

This optional walkthrough shows how the example applies the framework's
pipeline, node, buffer, and host model.

Build Configuration: CMakeLists.txt
***********************************

|CMakeLists.txt| selects the platform and target before framework
initialization:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.31)

   set(DXRT_PLATFORM "posix" CACHE STRING "Framework platform layer")
   set(DXRT_TARGET "host" CACHE STRING "Target board/SoC/subsystem")
   set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
   find_package(DataxRtFramework 0.4.0 REQUIRED)

   project(host_posix LANGUAGES CXX C)

``posix`` selects the Linux platform layer; ``host`` selects the native target.
The framework prepares the build before ``project()`` selects compilers and
loads its remaining components when that call completes. Standard package
discovery keeps this file independent of the framework checkout's location.

.. collapsible:: Advanced: Enable debug logging

   Set ``DXRT_LOG_LEVEL`` while configuring a direct CMake build:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/host_posix"
      $cmake -S . -B build -DDXRT_LOG_LEVEL=4
      $cmake --build build

   The default is ``3`` (informational messages). See the `logging guide`_ for
   the available levels and their behavior.

.. code-block:: cmake

   add_executable(app
       src/main.cpp
   )

   target_link_libraries(app
       dxrt::gain
       dxrt::counter
       dxrt::thread_per_task_executor
       dxrt::in_process_link
   )

The executable owns the example's source. Linked framework modules supply the
counter, gain, threaded executor, and in-process communication implementation.
No application Kconfig file is needed for this POSIX build.

Host and Node Identifiers: src/main.cpp
***************************************

|src/main.cpp| contains all application behavior. Its includes bring in the
pipeline APIs, thread abstraction, node types, link, and executors.
The two enums give hosts and node instances stable IDs:

.. code-block:: cpp

   enum Host : HostId
   {
       HostIdController,
       HostIdWorker1,
       HostIdWorker2
   };

   enum NodeIds : NodeId
   {
       NodeControllerCounter,
       NodeControllerGain,
       NodeWorker1Gain1,
       NodeWorker1Gain2,
       NodeWorker2Gain
   };

Host IDs identify the participants in communication. Node IDs identify
instances, so Worker1's two gain stages have different IDs even though they
use the same node type.

Pipeline and Parameters
***********************

The ``pipeline`` definition lists each chain's nodes in signal-flow order.
This excerpt is Chain 1's node list and chain-level parameters:

.. code-block:: cpp

   .nodes = {
       {.id = NodeControllerCounter, .host = HostIdController},
       {.id = NodeWorker1Gain1, .host = HostIdWorker1,
        .parameters = {{.name="scale", .value="2", .channel=atl::Some<uint8_t>(2)}}},
       {.id = NodeWorker1Gain2, .host = HostIdWorker1},
       {.id = NodeControllerGain, .host = HostIdController},
       {.id = NodeWorker2Gain, .host = HostIdWorker2},
   },
   .chain_parameters = {{.name="scale", .value="1.1"}}

Each entry associates a node instance with a host. Consecutive nodes assigned
to different hosts communicate through the link. The node-specific ``scale``
entry illustrates a channel-qualified parameter; the chain parameter supplies
a chain-wide setting. Chain 2 reuses the counter, Worker1's first gain, and
Worker2's gain, with a node-specific scale of ``3``.

.. note::

   Chain IDs are zero-based: Chain 1 has ID ``0`` and Chain 2 has ID ``1``.
   The console output uses IDs, while the diagrams use their display names.

Registering Node Implementations
********************************

``make_factory`` connects those IDs to concrete node types:

.. code-block:: cpp

   return NodeFactory()
       .add<CounterNode<uint32_t>>(NodeControllerCounter, "Controller_CounterNode")
       .add<GainNode>(NodeControllerGain, "Controller_GainNode")
       .add<GainNode>(NodeWorker1Gain1, "Worker1_GainNode1")
       .add<GainNode>(NodeWorker1Gain2, "Worker1_GainNode2")
       .add<GainNode>(NodeWorker2Gain, "Worker2_GainNode");

The counter produces ``uint32_t`` values. All gain instances use ``GainNode``;
their pipeline entries provide the configuration. Each host creates its own
factory so its runtime can instantiate the nodes it owns.

Connecting Hosts and Choosing Executors
***************************************

All three hosts share one application-owned message bus. The controller connects
to the pipeline's hosts and creates the lifecycle manager:

.. code-block:: cpp

   static auto s_bus = atl::make_rc<InProcessLink::Bus>();

   // Inside controller_main():
   auto hosts = pipeline.get_unique_hosts();
   auto controller_link = atl::make_rc<InProcessLink>(HostIdController, s_bus);
   controller_link->connect(hosts);
   auto factory = make_factory();
   auto pm = create_pipeline_manager(
       pipeline, atl::move(factory), controller_link, atl::make_rc<ThreadPerTaskExecutor>()
   );

``InProcessLink`` carries commands and data within the Linux process.
The controller's ``PipelineManager`` owns chain lifecycle decisions.
The workers instead enter child-host runtimes:

.. code-block:: cpp

   static void worker1_main()
   {
       auto worker1_link = atl::make_rc<InProcessLink>(HostIdWorker1, s_bus);
       auto factory = make_factory();
       run_host(pipeline, atl::move(factory), worker1_link, atl::make_rc<ThreadPerTaskExecutor>());
   }

   static void worker2_main()
   {
       auto worker2_link = atl::make_rc<InProcessLink>(HostIdWorker2, s_bus);
       auto factory = make_factory();
       run_host(pipeline, atl::move(factory), worker2_link, atl::make_rc<CooperativeExecutor>());
   }

Controller and Worker1 use a thread-per-task executor. Worker2 demonstrates
the cooperative executor with the same pipeline and link APIs. ``run_host``
handles incoming lifecycle commands for each worker.

Switching Chains
****************

``run_chain`` requests a running state and checks whether the chain is known:

.. code-block:: cpp

   if (!pm->set_state(ChainState::RUNNING, atl::Some(chain_id))) {
       printf("ERROR: Unknown chain %u\n", chain_id);
       return;
   }

The state machine progresses through the intermediate lifecycle states.
The helper polls the manager while giving worker threads time to execute:

.. code-block:: cpp

   for (int i = 0; i < iterations; ++i) {
       pm->poll();
       Thread::sleep_ms(10);
   }

It then requests ``ChainState::UNLOADED``, checks that request, and polls five
more times to process pending transitions. The controller calls the helper in
this order:

.. code-block:: cpp

   run_chain(pm.get(), 0, ITERATIONS_PER_CHAIN);
   run_chain(pm.get(), 1, ITERATIONS_PER_CHAIN);
   run_chain(pm.get(), 0, ITERATIONS_PER_CHAIN);

``ITERATIONS_PER_CHAIN`` is ``10``. These are controller polls, not a
synchronized sample count across all hosts. A final loop polls another 100
times with a 10 ms sleep so the child hosts can drain pending commands before
shutdown.

Starting and Joining Threads
****************************

``main`` starts the worker hosts before running the controller:

.. code-block:: cpp

   auto worker1_handle = Thread::spawn(&worker1_main);
   auto worker2_handle = Thread::spawn(&worker2_main);

   Thread::sleep_ms(50);

   controller_main();

   worker1_handle.join();
   worker2_handle.join();
   printf("Done!\n");
   return 0;

The brief sleep gives the workers time to enter their runtimes; it is not a
general-purpose readiness handshake. Joining both threads ensures the process
does not exit while its child-host runtimes are still active.

Supporting Files
****************

|cim.mk| integrates the example into the workspace Makefile; its targets are
described in `Workspace Commands`_. |CMakePresets.json|
includes shared framework presets for developer and CI use. Neither defines
required application behavior; the workspace target delegates to the same
CMake project.

.. tip::

   To experiment, change the pipeline, node parameters, or executor selection
   in |src/main.cpp|. Reuse the framework's link and executor implementations
   rather than copying them.

Next Steps
----------

* `Build Your First Custom Node`_ is the next tutorial: write a node and
  connect it to a host signal chain.
* `Build a Signal-Chain App with the CLI`_ generates an application like this
  one from YAML.
* `Pipeline Runtime`_ lists the runtime states, executors, and message links.
* `Pipeline Architecture`_ and `Signal Chain Concepts`_ explain the model.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them; `Build an Example
  Outside the Framework`_ covers building a copy.

.. source-link-targets

.. _Workspace Commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _Activate the Workspace: ../../targets/datax-rt-framework/doc/activate-workspace.rst
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _Signal Chain Concepts: ../../doc/explanation/signal-chain.rst
.. _Build Your First Custom Node: ../custom_node/README.rst
.. _Build a Signal-Chain App with the CLI: ../../doc/user-guide/cli-guide.rst
.. _Pipeline Runtime: ../../doc/reference/pipeline-runtime.rst
.. _Build an Example Outside the Framework: ../../doc/user-guide/build-an-example-outside-the-framework.rst

.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |src/main.cpp| replace:: `src/main.cpp <src/main.cpp>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
.. |CMakePresets.json| replace:: `CMakePresets.json <CMakePresets.json>`__
.. _logging guide: ../../doc/user-guide/configure-logging.rst
