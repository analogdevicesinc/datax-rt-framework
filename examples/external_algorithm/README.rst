.. doc-type: tutorial; audience: app-developer

External Algorithm
==================

What You Build
--------------

This example integrates external algorithm C code into a DataX-RT pipeline. The
algorithm here is a trivial gain, but the layout follows Simulink Embedded Coder
output, so you can swap in real generated code. The integration has three parts:

* ``algo/``: the algorithm, untouched C code.
* ``ext_gain_node/``: a module that wraps the algorithm in a glue node.
* the application: it only links the module.

On the host everything runs in one Linux process: a counter feeds the glue node,
and a check node compares each output sample with ``2 * input``.

Prerequisites
-------------

* A workspace configured with the `Code in Motion target integration`_.

The Algorithm
-------------

`algo/gain.h`_ and `algo/gain.c`_ use Embedded Coder naming:
``gain_initialize()``, ``gain_step()``, ``gain_terminate()``, the root input and
output ``gain_In1`` and ``gain_Out1``, and a tunable parameter ``gain_P.k``:

.. code-block:: c

   typedef float real32_T;

   typedef struct
   {
       real32_T k;
   } P_gain_T;

   P_gain_T gain_P = {2.0F};
   real32_T gain_In1;
   real32_T gain_Out1;

   void gain_step(void)
   {
       gain_Out1 = gain_P.k * gain_In1;
   }

Embedded Coder output defines ``real32_T`` in ``rtwtypes.h``; the header here
declares it directly. Replace the files in ``algo/`` with your generated code,
then list each generated ``.c`` file under ``SOURCES`` in
``ext_gain_node/CMakeLists.txt``.

The Glue Node
-------------

`ext_gain_node.cpp`_ describes the algorithm to ``ExternalNode<float>`` once, so
the application does not have to:

.. code-block:: cpp

   static const AlgorithmParameter params[] = {
       {.name = "k", .value_ptr = &gain_P.k},
   };

   static const AlgorithmDescriptor descriptor{
       .initialize = gain_initialize,
       .step = gain_step,
       .terminate = gain_terminate,
       .ext_inputs = &gain_In1,
       .ext_outputs = &gain_Out1,
       .num_inputs = 1,
       .num_outputs = 1,
       .element_size = sizeof(real32_T),
       .params = params,
       .num_params = 1,
   };

``params`` exposes ``gain_P.k`` as the runtime parameter ``k``. Generated
headers are plain C, so the file includes them inside ``extern "C"``.
`ext_gain_node.hpp`_ declares ``ExtGainNode``, a node derived from
``ExternalNode<float>``. The
descriptor must match the generated interface; ``ExternalNode`` copies one
sample per ``step()``.

Register the Module
-------------------

`ext_gain_node/CMakeLists.txt`_ compiles the algorithm and the glue node
together as one framework module:

.. code-block:: cmake

   register_module(
       NAME ext_gain_node
       SOURCES
           ${CMAKE_CURRENT_SOURCE_DIR}/../algo/gain.c
           ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node.cpp
       HEADERS
           ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node.hpp
       INCLUDE_DIRS
           ${CMAKE_CURRENT_SOURCE_DIR}
           ${CMAKE_CURRENT_SOURCE_DIR}/../algo
   )

The module does not list ``external_node`` as a dependency. Application modules
load before the framework's own, so the dependency would not exist yet; the
application links ``dxrt::external_node`` itself. The module folder also holds
`ext_gain_node.yaml`_, which lets the Codegen CLI (``datax-rt``) find the node.

Link the Application
--------------------

`CMakeLists.txt`_ adds the module folder before the framework loads, then
links it:

.. code-block:: cmake

   list(APPEND DXRT_EXTRA_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/ext_gain_node)
   find_package(DataxRtFramework 0.4.0 REQUIRED)

   project(external_algorithm LANGUAGES CXX C)

   add_executable(app main.cpp)
   enable_testing()
   add_test(NAME external_algorithm_gain COMMAND app)

   target_link_libraries(app PRIVATE
       dxrt::counter
       dxrt::external_node
       dxrt::ext_gain_node
   )

`main.cpp`_ includes ``ext_gain_node.hpp`` and registers the node with the
factory:

.. code-block:: cpp

   auto factory = NodeFactory()
                      .add<CounterNode<float>>(NodeRamp, "RAMP")
                      .add<ExtGainNode>(NodeGain, "GAIN")
                      .add<CheckNode>(NodeCheck, "CHECK");

Build and Run
-------------

From any directory in the activated workspace, build and run the example:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" external_algorithm

.. tip::

   To list all available targets for this example, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" external_algorithm-help

.. collapsible:: Advanced: Use the CMake workflow preset

   From this example directory, the preset runs the configure, build, and
   ``ctest`` self-check:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/external_algorithm"
      $cmake --workflow --preset host-external-algorithm

Check the Output
----------------

The check node compares every output sample with ``2 * input``. The output
contains a line that reports the result:

.. code-block:: text

   [INF][chain_seg] set_state_logged: [C0/LOCAL/S0] RUNNING
   PASS: 0 wrong

The application exits with status zero on ``PASS`` and one on ``FAIL``.

Other Ways
----------

* Register the module from the application's own ``CMakeLists.txt``: see the
  `Conv1D external node`_ example.
* Describe the algorithm with the codegen ``external`` node: see the
  `external algorithm guide`_.

.. source-link-targets

.. _algo/gain.h: algo/gain.h
.. _algo/gain.c: algo/gain.c
.. _ext_gain_node.cpp: ext_gain_node/ext_gain_node.cpp
.. _ext_gain_node.hpp: ext_gain_node/ext_gain_node.hpp
.. _ext_gain_node/CMakeLists.txt: ext_gain_node/CMakeLists.txt
.. _ext_gain_node.yaml: ext_gain_node/ext_gain_node.yaml
.. _CMakeLists.txt: CMakeLists.txt
.. _main.cpp: main.cpp
.. _cim.mk: cim.mk
.. _Conv1D external node: ../conv1d_node/README.rst
.. _external algorithm guide: ../../doc/user-guide/external-algorithm.rst
.. _Code in Motion target integration: ../../targets/datax-rt-framework/README.rst
