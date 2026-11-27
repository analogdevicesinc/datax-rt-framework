.. doc-type: reference; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _external-node-reference:

External Node
=============

.. description::

   Algorithm contract, YAML parameters, and generated AlgorithmDescriptor of
   the external node that wraps hand-written or Simulink-generated code.

This page describes the ``external`` :term:`node` (``ExternalNode``) for
application developers and integrators: the contract an algorithm must satisfy,
the YAML parameters that describe it, and the ``AlgorithmDescriptor`` the code
generator emits. For the integration steps, see
:doc:`../user-guide/external-algorithm`.

Algorithm Contract
------------------

The ``ExternalNode`` wraps any algorithm that follows the **initialize / step /
terminate** pattern, whether hand-written or Simulink-generated. The algorithm
must provide:

#. An **initialize** function (or ``nullptr`` if none needed).
#. A **step** function that reads from input variables and writes to output
   variables.
#. A **terminate** function (or ``nullptr`` if none needed).
#. Global or file-scope variables for inputs and outputs.

The node calls ``initialize()`` on start, ``step()`` on every poll, and
``terminate()`` on stop. During ``poll()``, the wrapper iterates over buffer
samples, copies each sample into the algorithm's input globals, calls
``step()``, and copies the output globals back to the output buffer.

YAML Parameters
---------------

.. list-table::
   :widths: 18 16 10 18 38
   :header-rows: 1

   * - Key
     - Type
     - Required
     - Default
     - Description
   * - ``include``
     - String
     - Yes
     - None
     - Main header file for the algorithm, declaring its extern symbols.
   * - ``element-type``
     - String
     - No
     - ``double``
     - Data type of one I/O element (e.g. ``real_T``, ``float``, ``int16_t``).
   * - ``sources``
     - List of strings
     - Yes
     - None
     - ``.c`` source files to compile.
   * - ``headers``
     - List of strings
     - No
     - ``[]``
     - ``.h`` header files to include in the build.
   * - ``compile-options``
     - List of strings
     - No
     - ``[]``
     - Extra compile flags applied to the algorithm sources (e.g.
       ``-ffast-math``).
   * - ``module-dependency``
     - String
     - No
     - The component's CMake module
     - CMake module the generated module depends on.
   * - ``initialize``
     - String
     - No
     - None
     - Symbol name of the initialize function.
   * - ``step``
     - String
     - Yes
     - None
     - Symbol name of the per-sample step function.
   * - ``terminate``
     - String
     - No
     - None
     - Symbol name of the terminate function.
   * - ``input-symbol``
     - String
     - Yes
     - None
     - Name of the first input global variable (or input struct).
   * - ``num-inputs``
     - Unsigned integer
     - No
     - ``1``
     - Number of input ports (channels).
   * - ``output-symbol``
     - String
     - Yes
     - None
     - Name of the first output global variable (or output struct).
   * - ``num-outputs``
     - Unsigned integer
     - No
     - ``1``
     - Number of output ports (channels).
   * - ``in-block``
     - Unsigned integer
     - No
     - ``1``
     - Samples per input channel consumed by one ``step()`` call. Must be
       greater than 0.
   * - ``out-block``
     - Unsigned integer
     - No
     - ``1``
     - Samples per output channel produced by one ``step()`` call. Must be
       greater than 0.
   * - ``algo-params``
     - List of strings
     - No
     - ``[]``
     - Names of the tunable parameters.
   * - (parameter names)
     - Any
     - No
     - None
     - Default values for each tunable parameter (e.g. ``gain_val1: 2.0``).

Paths in ``include``, ``sources``, and ``headers`` are resolved relative to the
``signal_chain.yaml`` file.

Generated ``AlgorithmDescriptor``
---------------------------------

The code generator produces a ``main.cpp`` that maps the algorithm's functions
and data to the ``ExternalNode`` interface:

.. code-block:: cpp

   #include "modules/external_node.hpp"

   extern "C" {
   #include "gain_param.h"
   }

   using namespace ADI::dxrt;

   static const AlgorithmParameter ext_algo_params[] = {
       {"gain_val1", &gain_val1},
       {"gain_val2", &gain_val2},
   };

   AlgorithmDescriptor ext_algo_desc{
       .initialize  = gain_param_initialize,
       .step        = gain_param_step,
       .terminate   = gain_param_terminate,
       .ext_inputs  = &gain_param_In1,
       .ext_outputs = &gain_param_Out1,
       .num_inputs  = 1,
       .num_outputs = 1,
       .element_size = sizeof(real_T),
       .params      = ext_algo_params,
       .num_params  = 2,
   };

Parameters listed in ``algo-params`` are exposed through the
``AlgorithmParameter`` array. The node maps each parameter name to its pointer
and updates the value before the next ``step()`` call.

Related
-------

* :doc:`../user-guide/external-algorithm`: the integration steps.
* :doc:`component-yaml-syntax`: the descriptor of the ``external`` component.
* :doc:`signal-chain-yaml-syntax`: where the node and its parameters appear.
