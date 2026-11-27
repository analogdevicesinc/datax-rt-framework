.. doc-type: tutorial; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Build Your First Custom Node
============================

.. description::

   Implement a moving-average node, connect it to a host signal chain, and
   check its samples with the supplied driver and tests.

What You Will Build
-------------------

Write a moving-average node, connect it to a signal chain, and check its
output on your Linux host. This tutorial is for C++ developers writing their
first ``Node`` subclass; no hardware or extension package is required.

.. code-block:: text

   CounterNode<float> --> MovingAverageNode --> CaptureNode
      [2, 4, 6, 8]          window-size=2        [1, 3, 5, 7]

You will implement the node in a separate application directory using the
driver, tests, and build configuration shipped with this example. The
completed solution remains in ``examples/custom_node`` for comparison.
The application checks the samples, prints ``PASS``, and exits.

Before You Begin
----------------

* Activate a workspace, as described in `Activate the Workspace`_, that
  contains the framework checkout and ``datax-rt`` CLI. For a first workspace,
  follow the `Quick Start`_.
* Use CMake 3.31 or later and a C++20 compiler.
* Be comfortable with C++ classes, overrides, and templates.

The commands use the activated workspace's ``DATAX_RT_FRAMEWORK_ROOT``;
activation also puts the framework on the CMake package search path, so
``cmake`` needs no ``CMAKE_PREFIX_PATH``.
Use a fresh ``~/custom-node-tutorial`` directory for your work.

Build the Node
--------------

#. **Prepare the application.**

   Copy the supplied build configuration, chain driver, and tests, but not
   the completed node:

   .. shell::

      $mkdir -p ~/custom-node-tutorial/src ~/custom-node-tutorial/tests
      $cd ~/custom-node-tutorial
      $cp "$DATAX_RT_FRAMEWORK_ROOT/examples/custom_node/CMakeLists.txt" .
      $cp "$DATAX_RT_FRAMEWORK_ROOT/examples/custom_node/src/main.cpp" src/
      $cp "$DATAX_RT_FRAMEWORK_ROOT/examples/custom_node/tests/moving_average_node_test.cpp" tests/

   You now have a driver that expects ``MovingAverageNode`` and tests that
   describe its behavior. Leave these supplied files unchanged while you
   implement the node.

#. **Declare the node.**

   Create ``src/moving_average_node.hpp`` with the following content, also
   available in |src/moving_average_node.hpp|:

   .. literalinclude:: ../../examples/custom_node/src/moving_average_node.hpp
      :language: cpp

   The class holds one history ring and write position per channel.
   ``m_window_size`` starts at four samples. The node uses ATL containers,
   like the rest of the framework; see `Analog Template Library (ATL)`_ for
   the ATL conventions.

#. **Configure the buffers and initialize history.**

   Create ``src/moving_average_node.cpp`` with the beginning of
   |src/moving_average_node.cpp|:

   .. literalinclude:: ../../examples/custom_node/src/moving_average_node.cpp
      :language: cpp
      :end-before: void MovingAverageNode::poll()

   Check that ``configure`` rejects non-``float`` input before allocating a
   matching output buffer. ``start`` creates a zero-filled history for each
   channel. For the complete lifecycle and state transitions, see
   `Node Lifecycle`_; you do not need to implement the unused hooks here.

#. **Process a buffer.**

   Append these methods to the same implementation file:

   .. literalinclude:: ../../examples/custom_node/src/moving_average_node.cpp
      :language: cpp
      :start-at: void MovingAverageNode::poll()
      :end-before: atl::Span<const DynamicParameter> MovingAverageNode::get_params()

   ``poll`` waits for filled input and empty output. Each sample replaces the
   oldest history entry; averaging the ring produces the output sample.
   History survives across buffers until ``stop`` or a window change.

   With a two-sample window, the first input ``2`` is averaged with an
   initial zero, producing ``1``. The next input ``4`` is averaged with
   ``2``, producing ``3``. After processing, the node marks the input empty
   and output filled. See `Buffers and Layouts`_ for the buffer protocol
   and channel iterators.

#. **Expose the window parameter.**

   Append the rest of the implementation:

   .. literalinclude:: ../../examples/custom_node/src/moving_average_node.cpp
      :language: cpp
      :start-at: atl::Span<const DynamicParameter> MovingAverageNode::get_params()

   ``window-size`` is shared by the node's channels. Invalid names or values
   produce an error log and leave the valid window unchanged.
   Invalid initial parameters make ``configure`` fail; a valid runtime
   update restarts the zero-filled history.

#. **Build and check your implementation.**

   From ``~/custom-node-tutorial``, build the supplied driver and tests:

   .. note::

      This direct CMake step is intentional. The workspace Make target builds
      the completed source under ``examples/custom_node``; it cannot build the
      learner-owned copy in ``~/custom-node-tutorial``.

   .. shell::

      $cmake -S . -B build
      $cmake --build build
      $ctest --test-dir build --output-on-failure --no-tests=error

   All eight tests should pass. Seven test cases exercise the node directly;
   ``custom_node_smoke`` runs the full signal chain. If a test fails, compare
   your implementation with the completed source linked above before
   continuing. If you intentionally reuse ``build/`` with a different
   generator or cached input, clean or recreate it first; see the
   `CMake build directory rule`_.

#. **Describe your node.**

   Create ``src/moving_average_node.yaml`` with the contents of
   |src/moving_average_node.yaml|:

   .. literalinclude:: ../../examples/custom_node/src/moving_average_node.yaml
      :language: yaml

   Validate your descriptor:

   .. shell::

      $datax-rt component validate src/moving_average_node.yaml

   The command reports ``OK`` followed by the descriptor path. Check that
   ``window-size``, its default, and its bounds match your implementation.
   The descriptor declares a ``float`` input and output and identifies the
   C++ class and header.

   This application wires its factory in C++, not through generated code.
   Validating this local descriptor does not install it in the CLI's
   component registry. See `Component Discovery`_ and the
   `Component YAML Syntax`_ when you are ready to package the node.

Build, Run, and Check
---------------------

Run the application you built:

.. shell::

   $./build/app

You see these lines among the framework logs:

.. code-block:: text

   Moving average: [1, 3, 5, 7]
   PASS: custom node produced the expected samples

The driver requests the running state, polls until it captures a buffer,
then unloads the chain. It checks all four samples and exits with status
zero. Missing output or a wrong sample produces an error and a nonzero exit
status instead of ``PASS``.

What You Built
--------------

You implemented a ``Node`` subclass, connected it to a host signal chain, and
checked it with eight tests and the application's ``PASS`` line. The tutorial
is complete when the descriptor validates, all eight tests pass, and this
output appears.

Code Walkthrough
----------------

These optional sections connect your implementation to the supplied
application.

Module Registration: |CMakeLists.txt|
*************************************

The supplied build file registers your source as ``dxrt::moving_average``
and links the same implementation into the app and tests:

.. literalinclude:: ../../examples/custom_node/CMakeLists.txt
   :language: cmake
   :start-at: register_module(
   :end-before: enable_testing()

Keep the node local to the application; you do not need to modify
``lib/modules/CMakeLists.txt``. See `Module Registration`_ for the complete
keyword reference.

Factory and Chain: |src/main.cpp|
*********************************

The driver's ``pipeline`` gives all three nodes host ID ``0``. It configures
the counter to emit four samples from ``2`` to ``8``, and gives your node a
two-sample window. Its factory associates each node ID with its C++ type:

.. literalinclude:: ../../examples/custom_node/src/main.cpp
   :language: cpp
   :start-at:     auto factory = NodeFactory()
   :end-before:     auto manager = create_pipeline_manager

The default local link and cooperative executor keep this example in one
thread. ``CaptureNode`` retains the first output buffer's samples for the
driver's numerical check.

Node Tests: |tests/moving_average_node_test.cpp|
************************************************

The tests cover zero-filled startup, history across buffers, channel
independence, both buffer layouts, backpressure, window changes and bounds,
input rejection, and stop/start reset. Rejection tests deliberately emit
error logs. For the test runner and assertions, see `Testing`_.

Run the Shipped Solution
************************

To compare your result with the completed example, run it from any directory
in the activated workspace:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" custom_node

.. tip::

   To list all available targets for this example, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" custom_node-help

This workspace target builds the shipped solution, runs its application, and
shows the same ``PASS`` result as the tutorial copy.

.. collapsible:: Advanced: Build the shipped solution with CMake

   Use the example's directory and plain CMake:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/custom_node"
      $cmake -S . -B build
      $cmake --build build
      $./build/app
      $ctest --test-dir build --output-on-failure --no-tests=error

   Its |CMakePresets.json| also provides a configure/build/test workflow:

   .. shell::

      $cmake --workflow --preset custom-node

   Run that preset from the example directory that owns it. The development
   container selects the same Ninja generator for plain CMake commands; on
   other systems, clean or recreate the binary directory before switching
   entry points with a different generator.

Next Steps
----------

* `Conv1D external node`_: the next tutorial wraps generated algorithm code
  as an external node.
* `Node and Buffer API`_: look up the framework's C++ interfaces.
* `Pipeline Architecture`_: understand the distributed runtime model.
* `Add a Template Node`_: support additional sample types.
* `Add and Configure Logging`_: choose logging levels and module names.
* `Integrate an External Algorithm`_: wrap existing algorithm code instead of
  writing a new processing node.
* `Set Up and Build a Framework Checkout`_: contribute a reusable node to the
  framework.
* Other ways to run: `Workspace Commands`_ lists the workspace ``make``
  entry points, such as ``sdk-run`` with ``DXRT_EXAMPLE=custom_node``, which
  run the shipped solution rather than your tutorial directory.

.. source-link-targets

.. _Activate the Workspace: ../../targets/datax-rt-framework/doc/activate-workspace.rst
.. _Quick Start: ../../doc/examples/quick-start.rst
.. _Node Lifecycle: ../../doc/explanation/signal-chain.rst#lifecycle
.. _Buffers and Layouts: ../../doc/explanation/signal-chain.rst#buffer-and-bufferconfig
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _Component Discovery: ../../doc/reference/package-descriptors/package-layout.rst#node-descriptors
.. _Component YAML Syntax: ../../doc/reference/component-yaml-syntax.md
.. _Module Registration: ../../doc/reference/package-descriptors/package-layout.rst#module-registration
.. _Node and Buffer API: ../../doc/api/framework/core.rst
.. _Testing: ../../doc/reference/testing.rst
.. _Add a Template Node: ../../doc/developer-guide/adding-nodes.rst
.. _Add and Configure Logging: ../../doc/user-guide/configure-logging.rst
.. _Integrate an External Algorithm: ../../doc/user-guide/external-algorithm.rst
.. _Set Up and Build a Framework Checkout: ../../doc/developer-guide/framework-development.rst
.. _Analog Template Library (ATL): ../../doc/explanation/atl.rst
.. _Workspace Commands: ../../doc/reference/workspace/commands.rst
.. _Conv1D external node: ../conv1d_node/README.rst

.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |CMakePresets.json| replace:: `CMakePresets.json <CMakePresets.json>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
.. |src/main.cpp| replace:: `src/main.cpp <src/main.cpp>`__
.. |src/moving_average_node.hpp| replace:: `src/moving_average_node.hpp <src/moving_average_node.hpp>`__
.. |src/moving_average_node.cpp| replace:: `src/moving_average_node.cpp <src/moving_average_node.cpp>`__
.. |src/moving_average_node.yaml| replace:: `src/moving_average_node.yaml <src/moving_average_node.yaml>`__
.. |tests/moving_average_node_test.cpp| replace:: `tests/moving_average_node_test.cpp <tests/moving_average_node_test.cpp>`__

.. _CMake build directory rule: ../../doc/reference/cmake-integration.rst#cmake-build-directories
