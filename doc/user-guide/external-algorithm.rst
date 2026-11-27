.. doc-type: how-to; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _external-algorithm:

Integrate an External Algorithm
===============================

.. description::

   Add a hand-written or Simulink-generated C algorithm to a signal chain as
   an external node, then generate, build, and run the application with the
   Codegen CLI.

This guide is for application developers who integrate an external processing
algorithm into a DataX-RT signal chain using the ``ExternalNode``. The
algorithm can be hand-written C/C++ code or Simulink-generated C code --- the
same workflow applies to both. At the end, the generated application builds
and runs your algorithm as a :term:`node` of the chain. You use the
:term:`Codegen CLI` (``datax-rt``) for this.

The algorithm must follow the **initialize / step / terminate** pattern; see
:ref:`external-node-reference` for the full contract and field reference.

Prerequisites
-------------

* An algorithm with separate **initialize**, **step** (per-sample), and
  **terminate** functions, plus global (or file-scope) input/output variables.
* An activated workspace; see the prerequisites of :doc:`cli-guide`.
* CMake 3.31+, Ninja, and a C++20 compiler (for Linux/POSIX builds).

If your algorithm comes from Simulink, export it with **Embedded Coder** (ERT
target) before proceeding.

Steps
-----

#. Place your algorithm source folder next to your ``signal_chain.yaml``.
   Paths in the node definition are resolved relative to the YAML file, so
   keeping them side by side keeps the configuration simple.

   .. code-block:: text

      my_project/
        signal_chain.yaml
        gain_param/           # Simulink-generated or hand-written algorithm
          gain_param.h
          gain_param.c
          ...

#. Add an ``external`` node entry under the chain's ``nodes:`` list in your
   ``signal_chain.yaml``:

   .. code-block:: yaml
      :caption: signal_chain.yaml

      version: "1.0"
      name: external_node_posix
      platform: posix

      settings:
        log-level: 3

      targets:
        - id: main
          role: parent
          target: host

      chains:
        - id: chain1
          target: main
          nodes:
            - id: sinewave-double
              parameters:
                frequency: 5.0
                amplitude: 1.0
                offset: 0.0
                phase: 0.0
                sample-rate: 100.0
                num-samples: 1024
                num-channels: 1

            - id: external
              parameters:
                include: gain_param/gain_param.h
                element-type: real_T
                sources:
                  - gain_param/gain_param.c
                headers:
                  - gain_param/rtwtypes.h
                  - gain_param/gain_param.h
                  - gain_param/gain_param_types.h
                  - gain_param/gain_param_private.h
                initialize: gain_param_initialize
                step: gain_param_step
                terminate: gain_param_terminate
                input-symbol: gain_param_In1
                num-inputs: 1
                output-symbol: gain_param_Out1
                num-outputs: 1
                algo-params: [gain_val1, gain_val2]
                gain_val1: 2.0
                gain_val2: 3.0

   For the meaning of each field, see :ref:`external-node-reference`.

   For a hand-written algorithm, adapt the field values accordingly:

   .. code-block:: yaml

      - id: external
        parameters:
          include: my_gain/my_gain.h
          element-type: sample_t
          sources:
            - my_gain/my_gain.c
          headers:
            - my_gain/my_gain.h
          initialize: my_gain_init
          step: my_gain_step
          terminate: my_gain_term
          input-symbol: my_gain_input
          num-inputs: 1
          output-symbol: my_gain_output
          num-outputs: 1
          algo-params: [my_gain_factor]
          my_gain_factor: 1.0

#. Validate the chain from the directory that holds ``signal_chain.yaml``:

   .. shell::

      $cd /path/to/my_project
      $datax-rt -v chain validate signal_chain.yaml

   You see:

   .. code-block:: text

      OK   signal_chain.yaml

#. Generate the application. The command writes it to
   ``$DATAX_RT_FRAMEWORK_WORKSPACE/apps``, copies your algorithm sources
   into the generated application, and prints the files it wrote:

   .. shell::

      $datax-rt -v chain generate signal_chain.yaml

   You see ``Generated <n> file(s) in`` followed by the path of the
   ``apps`` directory.

#. Build and run from the workspace root with
   ``make external_node_posix-build`` and ``make external_node_posix-run``;
   see the build step of :doc:`cli-guide`.

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_WORKSPACE"
      $make external_node_posix-run

   To build by hand instead, use the generated app directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_WORKSPACE/apps/external_node_posix"
      $cd external_node_posix_main
      $cmake -S . -B build
      $cmake --build build
      $./build/app

Verify
------

The build finishes without errors and produces the executable ``app``.
``make external_node_posix-run`` runs it for you; after the manual build, run
``./build/app`` in a terminal. At log level 3 it prints the start-up lines and
runs until you stop it with :kbd:`Ctrl+C`. The two lines that show your
algorithm received its parameters are:

.. code-block:: text

   [INF][ExternalNode] set_param: EXTERNAL: set gain_val1 = 2.0
   [INF][ExternalNode] set_param: EXTERNAL: set gain_val2 = 3.0

Change Parameters at Runtime
----------------------------

Parameters listed in ``algo-params`` can be changed while the chain runs; the
new value is applied before the next ``step()`` call:

.. code-block:: cpp

   pm->set_param(
       ChainId{1},
       NodeExternal,
       ParameterValue{
           .name = "gain_val1",
           .value = String::from(5.0),
       }
   );

Re-tuning a deployment is a YAML edit or a runtime ``set_param`` call --- no
Simulink rebuild or recompilation required. The generated ``main.cpp`` maps
these parameters to the algorithm; see :ref:`external-node-reference`.

.. _external-algorithm-reuse-as-node:

Reuse the Algorithm as a Node
-----------------------------

To reuse one algorithm in several applications, wrap it in a module together
with a small glue node. The application then only links the module. Simulink
Embedded Coder output is the reference case; the steps are the same for a
hand-written algorithm.

#. Generate the algorithm, then copy its sources into one module folder, for
   example ``rtss_he_node/``.

#. In that folder, derive the glue node from ``ExternalNode<T>`` and pass it
   the ``AlgorithmDescriptor`` of your algorithm:

   .. code-block:: cpp
      :caption: rtss_he_node/rtss_he_node.hpp

      #pragma once

      #include "modules/external_node.hpp"

      namespace ADI::dxrt {

      class RtssHeNode : public ExternalNode<float>
      {
      public:
          RtssHeNode(NodeId id, atl::String name);
      };

      } // namespace ADI::dxrt

   .. code-block:: cpp
      :caption: rtss_he_node/rtss_he_node.cpp

      #include "rtss_he_node.hpp"

      #include "rtss_he.h"

      namespace ADI::dxrt {

      static const AlgorithmDescriptor descriptor{/* ... */};

      RtssHeNode::RtssHeNode(NodeId id, atl::String name) :
          ExternalNode<float>(id, atl::move(name), descriptor)
      {}

      } // namespace ADI::dxrt

   Here ``descriptor`` is the ``AlgorithmDescriptor`` defined above the
   constructor, as in :doc:`../examples/conv1d-node`. For its fields, see
   :ref:`external-node-reference`.

#. Register the sources and the include directory:

   .. code-block:: cmake
      :caption: rtss_he_node/CMakeLists.txt

      register_module(
          NAME rtss_he_node
          SOURCES
              ${CMAKE_CURRENT_SOURCE_DIR}/rtss_he.c
              ${CMAKE_CURRENT_SOURCE_DIR}/rtss_he_node.cpp
          HEADERS
              ${CMAKE_CURRENT_SOURCE_DIR}/rtss_he.h
              ${CMAKE_CURRENT_SOURCE_DIR}/rtss_he_node.hpp
          INCLUDE_DIRS
              ${CMAKE_CURRENT_SOURCE_DIR}
      )

   Code that uses the node includes the header relative to ``INCLUDE_DIRS``,
   here ``#include "rtss_he_node.hpp"``.

#. Make the folder visible to the framework. Either set
   :envvar:`DXRT_EXTRA_MODULES` to the folder, or put it in a minimal
   package; see :ref:`package-single-node`. To use the node in a generated
   chain, also add a node YAML, described there.

#. Link the module in the application. The application's ``project()`` must
   enable ``C`` as well as ``CXX``:

   .. code-block:: cmake

      target_link_libraries(app PRIVATE dxrt::external_node dxrt::rtss_he_node)

.. note::

   The module cannot list ``external_node`` in ``MODULE_DEPENDENCIES``; the
   application links ``dxrt::external_node`` itself. See
   :ref:`package-single-node` for the load-order rule.

Next Steps
----------

* :doc:`../reference/external-node`: every ``external`` node field and the
  generated algorithm contract.
* :doc:`pipeline-shell`: change node params of a running Zephyr build from
  its shell.
* :doc:`cli-guide`: the validate and generate workflow in detail.
