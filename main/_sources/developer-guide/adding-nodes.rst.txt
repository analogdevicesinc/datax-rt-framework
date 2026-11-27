.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _add-template-node:

Add a Template Node
===================

.. description::
   Implement a sample-type-parameterized node and expose its aliases to signal
   chain YAML.

Implement a sample-type-parameterized node and expose its aliases to signal
chain YAML. For a plain, non-template node, use the complete
:doc:`/examples/custom-node` walkthrough instead. For design trade-offs, see
:doc:`../explanation/template-nodes`.

Prerequisites
-------------

* A framework checkout with ``DATAX_RT_FRAMEWORK_ROOT`` set; see
  :ref:`framework-development`.
* Familiarity with the ``Node`` interface and component descriptors; see
  :doc:`/examples/custom-node`.

Steps
-----

Template implementations are **header-only**: declare the class template and
define every member in the same ``.hpp``. A companion ``.cpp`` owns only the
Zephyr logging registration. Use ``lib/modules/counter_node.hpp`` and
``lib/modules/counter_node.cpp`` as the reference implementation.

#. Declare and define the class template in the header
   ``lib/modules/foo_node.hpp``.

   Keep the class in its normal namespace. Use ``DXRT_LOG_MODULE_USE`` inside
   the class body so non-Zephyr builds keep a meaningful module name; Zephyr
   header logs use the companion registration added below. See
   :ref:`Header-Only Templates <logging-header-only>`.

   .. code-block:: cpp

      namespace ADI::dxrt {

      template<typename SampleType = uint32_t>
      class FooNodeBase : public Node
      {
          static_assert(atl::is_arithmetic_v<SampleType>,
                        "FooNodeBase: SampleType must be an arithmetic type");

      public:
          FooNodeBase(NodeId id, atl::String name);
          ~FooNodeBase() override = default;

          bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
          void poll() override;
          // ... rest of the Node overrides you need

      private:
          DXRT_LOG_MODULE_USE(foo_node);

          // ... member data
      };

#. Define every member out-of-line, inside the same namespace block.

   Right after the class definition, define each method exactly as you would in
   a ``.cpp``, just left in the ``.hpp``:

   .. code-block:: cpp

      template<typename SampleType>
      FooNodeBase<SampleType>::FooNodeBase(NodeId id, atl::String name) :
          Node(id, atl::move(name))
      {
      }

      template<typename SampleType>
      void FooNodeBase<SampleType>::poll()
      {
          DXRT_LOG_DBG("polling");
          // ...
      }

      } // namespace ADI::dxrt

   Do **not** add an explicit instantiation block (``template class
   FooNodeBase<float>;`` etc.) --- that's the older pattern this one replaces.
   See :doc:`../explanation/template-nodes` for when you'd deliberately still
   want it instead.

#. Add ``lib/modules/foo_node.cpp`` with the Zephyr logging registration. Keep
   template member definitions and explicit instantiations out of this file:

   .. code-block:: cpp

      #include "core/logging.hpp"

      namespace ADI::dxrt {

      DXRT_LOG_MODULE_REGISTER(foo_node, DXRT_LOG_LEVEL);

      } // namespace ADI::dxrt

#. Register the header and the Zephyr-only companion in
   ``lib/modules/CMakeLists.txt``:

   .. code-block:: cmake

      register_module(
          NAME foo
          ZEPHYR_SOURCES
              ${CMAKE_CURRENT_SOURCE_DIR}/foo_node.cpp
          HEADERS
              ${CMAKE_CURRENT_SOURCE_DIR}/foo_node.hpp
      )

#. Expose sample types through the component YAML ``lib/modules/foo_node.yaml``.

   .. code-block:: yaml

      template:
        arguments: [SampleType]
        aliases:
          foo-float:
            SampleType: float
          foo-int16:
            SampleType: int16_t

      build:
        class-name: FooNodeBase<SampleType>
        header: modules/foo_node.hpp

   Adding a new alias here is enough to let a signal chain use a new sample
   type --- no C++ change required, since the header-only template compiles for
   any type satisfying its ``static_assert``.

Verify
------

#. Add a small test instantiating a type that has not been used for the node
   before, following ``tests/unit/src/template_node_instantiation_test.cpp``,
   so that it checks configuration and output independently of any YAML alias.

#. Run the applicable tests using :doc:`run-framework-tests`. The run ends with
   the CTest summary ``100% tests passed``; the new instantiation compiled and
   linked without an explicit-instantiation list.

#. Build a signal chain that uses the YAML alias. The build completes, and on
   Zephyr the logging registration links.

Next Steps
----------

* :doc:`/examples/custom-node`: the plain-node walkthrough.
* :doc:`../explanation/template-nodes`: design trade-offs.
* :ref:`logging-header-only`: portable template logging.
* :doc:`run-framework-tests`: run the tests for the new node.
