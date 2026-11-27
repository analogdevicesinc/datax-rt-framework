..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. include:: ../../examples/custom_node/README.rst
   :end-before: .. source-link-targets

.. _Activate the Workspace: ../user-guide/workspace/activate-workspace.html
.. _Quick Start: quick-start.html
.. _Node Lifecycle: ../explanation/signal-chain.html#lifecycle
.. _Buffers and Layouts: ../explanation/signal-chain.html#buffer-and-bufferconfig
.. _Pipeline Architecture: ../explanation/pipeline-architecture.html
.. _Component Discovery: ../reference/package-descriptors/package-layout.html#node-descriptors
.. _Component YAML Syntax: ../reference/component-yaml-syntax.html
.. _Module Registration: ../reference/package-descriptors/package-layout.html#module-registration
.. _Node and Buffer API: ../api/framework/core.html
.. _Testing: ../reference/testing.html
.. _Add a Template Node: ../developer-guide/adding-nodes.html
.. _Add and Configure Logging: ../user-guide/configure-logging.html
.. _Integrate an External Algorithm: ../user-guide/external-algorithm.html
.. _Set Up and Build a Framework Checkout: ../developer-guide/framework-development.html
.. _Analog Template Library (ATL): ../explanation/atl.html
.. _Workspace Commands: ../reference/workspace/commands.html
.. _Conv1D external node: conv1d-node.html
.. _CMake build directory rule: ../reference/cmake-integration.html#cmake-build-directories

.. |CMakeLists.txt| replace:: :dxrt-source-file:`CMakeLists.txt <examples/custom_node/CMakeLists.txt>`
.. |CMakePresets.json| replace:: :dxrt-source-file:`CMakePresets.json <examples/custom_node/CMakePresets.json>`
.. |cim.mk| replace:: :dxrt-source-file:`cim.mk <examples/custom_node/cim.mk>`
.. |src/main.cpp| replace:: :dxrt-source-file:`src/main.cpp <examples/custom_node/src/main.cpp>`
.. |src/moving_average_node.hpp| replace:: :dxrt-source-file:`src/moving_average_node.hpp <examples/custom_node/src/moving_average_node.hpp>`
.. |src/moving_average_node.cpp| replace:: :dxrt-source-file:`src/moving_average_node.cpp <examples/custom_node/src/moving_average_node.cpp>`
.. |src/moving_average_node.yaml| replace:: :dxrt-source-file:`src/moving_average_node.yaml <examples/custom_node/src/moving_average_node.yaml>`
.. |tests/moving_average_node_test.cpp| replace:: :dxrt-source-file:`tests/moving_average_node_test.cpp <examples/custom_node/tests/moving_average_node_test.cpp>`
