.. doc-type: how-to; audience: integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _package-create:

Create a Package
================

.. description::

   Create a DataX-RT package that provides a node module, and make the build
   and the Codegen CLI find it.

This guide shows integrators how to create a DataX-RT package that provides a
node module and make the build find it. Use it when you want to add nodes,
targets, or examples without changing the framework tree.

The steps use a package named ``acme`` that provides the node ``acme::scale``.

Prerequisites
-------------

* An activated workspace; see :doc:`/user-guide/workspace/activate-workspace`.
* Familiarity with the package files; see :ref:`package-layout`.

To share a single node without a full package, see
:ref:`package-single-node`.

Steps
-----

#. Create the package directory. Its name is the include prefix of every
   header in the package, so keep it equal to the package id.

   .. shell::

      $mkdir -p acme/modules

#. Add a guard ``acme/CMakeLists.txt``. Nothing in the build reads it, so it
   only stops someone from configuring the package as a project.

   .. code-block:: cmake

      cmake_minimum_required(VERSION 3.31)
      project(acme VERSION 0.3.0 LANGUAGES NONE)

      if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
          message(FATAL_ERROR
              "acme is a DataX-RT package. Configure an application that "
              "uses it instead.")
      endif()

#. Write the node header ``acme/modules/scale_node.hpp``. The node doubles
   every float sample; the custom-node tutorial (:doc:`/examples/custom-node`)
   explains each part of a node.

   .. code-block:: cpp
      :caption: acme/modules/scale_node.hpp

      #pragma once

      #include "core/node.hpp"

      namespace ADI::dxrt {

      class ScaleNode : public Node
      {
      public:
          ScaleNode(NodeId id, atl::String name);

          bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
          void poll() override;
      };

      } // namespace ADI::dxrt

#. Write the node implementation ``acme/modules/scale_node.cpp``.

   .. code-block:: cpp
      :caption: acme/modules/scale_node.cpp

      #include "acme/modules/scale_node.hpp"

      using namespace ADI::dxrt;

      ScaleNode::ScaleNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

      bool ScaleNode::configure(RcBuffer input, atl::Span<const ParameterValue>)
      {
          if (input == nullptr || !input->get_cfg().is_floating_point
              || input->get_cfg().element_size != sizeof(float)) {
              return false;
          }
          m_input = atl::move(input);
          m_output = atl::make_rc<Buffer>(m_input->get_cfg());
          return true;
      }

      void ScaleNode::poll()
      {
          if (m_input == nullptr || m_output == nullptr || m_input->is_empty()
              || m_output->is_filled()) {
              return;
          }
          for (uint32_t ch = 0; ch < m_input->channels(); ++ch) {
              auto input = m_input->channel_begin<float>(ch);
              auto output = m_output->channel_begin<float>(ch);
              for (uint32_t i = 0; i < m_input->elements_per_channel(); ++i) {
                  output[i] = 2.0f * input[i];
              }
          }
          m_input->mark_empty();
          m_output->mark_filled();
      }

#. Register the node module in ``acme/modules/CMakeLists.txt``. The file also
   marks the directory as a package root.

   .. code-block:: cmake
      :caption: acme/modules/CMakeLists.txt
      :emphasize-lines: 4-5

      find_package(DataxRtFramework 0.4 CONFIG REQUIRED)

      register_module(
          NAMESPACE acme
          NAME scale
          SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.cpp
          HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.hpp
      )

   The ``register_module()`` keywords are in :ref:`package-layout`.

#. Describe the node in ``acme/modules/scale_node.yaml``. Write the header
   as ``<package-directory>/<path-from-package-root>``.

   .. code-block:: yaml
      :caption: acme/modules/scale_node.yaml
      :emphasize-lines: 4,6

      id: scale
      type: node
      build:
        cmake-module: acme::scale
        class-name: ScaleNode
        header: acme/modules/scale_node.hpp

#. Optional: add ``acme/dxrt-package.yaml`` for a title, a description,
   package dependencies, or a changed layout. Without it the directory name
   is the package id and every default applies.

   .. code-block:: yaml

      name: acme
      title: ACME Package
      description: Nodes and targets for the ACME100 SoC.
      dependencies:
        packages: []

   Every key is in :ref:`package-layout`.

#. Optional: add ``acme/zephyr/module.yml`` when the package ships device
   tree bindings or Kconfig. The build appends the package to
   ``ZEPHYR_EXTRA_MODULES`` for you.

#. Make the package discoverable. Add its directory, not its parent, to
   :envvar:`DATAX_RT_PACKAGE_PATH`.

   .. shell::

      $export DATAX_RT_PACKAGE_PATH="$PWD/acme${DATAX_RT_PACKAGE_PATH:+:$DATAX_RT_PACKAGE_PATH}"

   An application selects the package with ``DXRT_REQUIRED_PACKAGE_IDS``;
   see :ref:`package-discovery` for the other discovery sources and the
   precedence between them.

#. Add package documentation: a ``README.rst`` at the package root, and a
   ``doc/`` directory for longer pages. See :ref:`package-documentation` for
   the build.

Verify
------

#. Check that the Codegen CLI finds the node. Save this chain, which uses
   the node ``scale``, as ``my_chain.yaml``:

   .. code-block:: yaml
      :caption: my_chain.yaml

      version: "1.0"
      name: my_chain
      platform: posix
      targets:
        - id: host0
          role: parent
          target: host
      chains:
        - id: chain1
          target: host0
          nodes:
            - id: sinewave-float
            - id: scale

   Validate it from the directory that holds the file. The CLI does not read
   :envvar:`DATAX_RT_PACKAGE_PATH`, so list the ``modules/`` directory of the
   package:

   .. shell::

      $DXRT_EXTRA_MODULES="$PWD/acme/modules" datax-rt chain validate my_chain.yaml

   You see ``OK   my_chain.yaml``. Without the variable, the command reports
   ``Unknown component type 'scale'``. The places the Codegen CLI reads,
   and what happens when two packages register the same node id, are in
   :ref:`package-discovery-cli` and :ref:`package-layout-node-descriptors`.

#. Configure an application that sets ``DXRT_REQUIRED_PACKAGE_IDS`` to
   ``acme`` and links ``acme::scale``; see :ref:`package-add-example`. Configure
   succeeds without a ``Cannot parse package descriptor`` or ``requires
   undiscovered package`` error.

Next Steps
----------

* :ref:`package-add-target`: add a SoC target to the package.
* :ref:`package-add-example`: add an example application that uses the
  package.
* :ref:`reference-package-descriptors`: the package layout, manifest, and
  discovery rules.
