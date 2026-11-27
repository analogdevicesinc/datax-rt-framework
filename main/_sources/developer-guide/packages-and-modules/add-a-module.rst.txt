.. doc-type: how-to; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _add-a-module:

Add a Module
============

.. description::

   Add a node module to the framework, to a package, or to a standalone
   folder: register it, describe the node, and link it from an application.

This guide is for framework contributors who add nodes under
:file:`lib/modules/`, and for integrators who share nodes from a package or
from a folder. At the end, an application links your module and the code
generator finds your node. Steps that differ between the routes use tabs.

The steps use the module ``scale`` with the node ``ScaleNode``. To write the
node itself, see :doc:`/developer-guide/adding-nodes`.

Choose Where the Module Lives
-----------------------------

The "Package" tab covers both a package in :file:`<framework>/packages` and
an external package on :envvar:`DATAX_RT_PACKAGE_PATH`; the steps that
differ say so. Which tool reads which variable is in
:ref:`package-discovery-readers`.

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Place
     - What it needs
   * - In the framework
     - Node sources and YAML in :file:`lib/modules/`, and a
       ``register_module(NAME ...)`` block in
       :file:`lib/modules/CMakeLists.txt`. No variable is needed.
   * - In a package inside the framework
     - :file:`<framework>/packages/<pkg>/modules/CMakeLists.txt` and the
       node YAML files. The build includes the module only when the package
       is selected; see :ref:`package-discovery-readers`. Without
       selection, linking fails with "target was not found".
   * - In an external package
     - :file:`<pkg>/modules/CMakeLists.txt`, the node YAML files,
       :envvar:`DATAX_RT_PACKAGE_PATH` set to the package root, and
       :envvar:`DXRT_EXTRA_MODULES` set to :file:`<pkg>/modules` for the
       Codegen CLI; see :ref:`cli-package-modules-targets`.
   * - In a standalone folder
     - A folder with a :file:`CMakeLists.txt` at its root that calls
       ``register_module``, and the node YAML files. Set
       :envvar:`DXRT_EXTRA_MODULES` to the folder, in the environment or
       with ``-D``. No manifest is needed. A package root, with the
       :file:`CMakeLists.txt` under :file:`modules/`, is logged as
       ``[DXRT] Module root '<root>' has no CMakeLists.txt — skipped``, and
       the application's link then fails with "target not found".

Prerequisites
-------------

* A framework checkout you can build; see :ref:`framework-development`.
* An application to link the module from.
* (Package routes) A package; see :ref:`package-create`.

.. _package-single-node:

Add a Single Reusable Node
--------------------------

#. Write the node sources, :file:`scale_node.hpp` and :file:`scale_node.cpp`.
   See :doc:`/developer-guide/adding-nodes`.

   .. tab-set::

      .. tab-item:: Framework

         Put them in :file:`lib/modules/`.

      .. tab-item:: Package

         Put them in :file:`<pkg>/modules/`.

      .. tab-item:: Standalone folder

         Put them at the root of the folder, for example :file:`scale/`.

#. Register the module in the :file:`CMakeLists.txt` of that directory.

   .. tab-set::

      .. tab-item:: Framework

         Add a block to :file:`lib/modules/CMakeLists.txt`. The module links
         as ``dxrt::scale``.

         .. code-block:: cmake

            register_module(
                NAME scale
                SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/scale/scale_node.cpp
                HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/scale/scale_node.hpp
            )

      .. tab-item:: Package

         Add :file:`<pkg>/modules/CMakeLists.txt`. A package should set a
         namespace.

         .. code-block:: cmake

            register_module(
                NAMESPACE acme
                NAME scale
                SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.cpp
                HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.hpp
                INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
            )

      .. tab-item:: Standalone folder

         Add :file:`scale/CMakeLists.txt`.

         .. code-block:: cmake

            register_module(
                NAME scale
                SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.cpp
                HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/scale_node.hpp
                INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
            )

   The ``register_module()`` keywords are in :ref:`package-layout`.

#. Describe the node in a node YAML next to the sources.

   .. tab-set::

      .. tab-item:: Framework

         ``header`` is relative to :file:`lib/`.

         .. code-block:: yaml

            version: "1.0"
            id: scale
            type: node
            description: Doubles every float sample.
            build:
              class-name: ScaleNode
              header: modules/scale/scale_node.hpp
              cmake-module: scale

      .. tab-item:: Package

         ``header`` is relative to the module's ``INCLUDE_DIRS``. A module
         with a namespace uses ``<ns>::<name>`` in ``cmake-module``.

         .. code-block:: yaml

            version: "1.0"
            id: scale
            type: node
            description: Doubles every float sample.
            build:
              class-name: ScaleNode
              header: scale_node.hpp
              cmake-module: acme::scale

      .. tab-item:: Standalone folder

         ``header`` is relative to the module's ``INCLUDE_DIRS``.

         .. code-block:: yaml

            version: "1.0"
            id: scale
            type: node
            description: Doubles every float sample.
            build:
              class-name: ScaleNode
              header: scale_node.hpp
              cmake-module: scale

#. Make the module discoverable.

   .. tab-set::

      .. tab-item:: Framework

         Nothing to add. The build and the Codegen CLI read
         :file:`lib/modules/`.

      .. tab-item:: Package

         This tab covers a package in :file:`<framework>/packages` and an
         external package alike. Inside the framework, nothing is needed
         for the Codegen CLI; for the build, see the table above. For an
         external package, set both variables:

         .. shell::

            $export DATAX_RT_PACKAGE_PATH=/path/to/acme
            $export DXRT_EXTRA_MODULES=/path/to/acme/modules

      .. tab-item:: Standalone folder

         .. shell::

            $export DXRT_EXTRA_MODULES=/path/to/scale

Link the Module
---------------

Link the module from the application:

.. code-block:: cmake

   target_link_libraries(app PRIVATE dxrt::scale)

The link name depends on the namespace:

* Without ``NAMESPACE``, ``register_module`` uses ``dxrt``. Link
  ``dxrt::<name>``.
* With ``NAMESPACE <ns>``, link ``<ns>::<name>``. The namespace must match
  ``[a-z][a-z0-9_]*``. Nothing ties it to the package name; ``packages/alif``
  uses ``NAMESPACE alif``. With a namespace, ``dxrt::<name>`` is not
  linkable.
* The node YAML ``build.cmake-module`` uses the same ``<ns>::<name>`` for
  modules outside ``dxrt``.

Modules from :envvar:`DXRT_EXTRA_MODULES` and packages load before
:file:`lib/modules/`. Their ``register_module`` cannot list framework modules
in ``MODULE_DEPENDENCIES``. Link those from the application instead.

Next Steps
----------

* :doc:`/developer-guide/adding-nodes`: write the node.
* :ref:`package-create`: grow the module into a full package.
* :ref:`external-algorithm-reuse-as-node`: wrap an external algorithm.
* :ref:`cli-package-modules-targets`: the Codegen CLI variables for modules.
