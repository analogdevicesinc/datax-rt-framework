.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _api-documentation:

API Documentation Comments
==========================

.. description::

   The Doxygen comment conventions, embedded Sphinx references, and Doxygen
   configuration that turn public C++ comments into API pages.

This page specifies the Doxygen comment conventions and Sphinx embedding
syntax for contributors documenting public C++ APIs. The generated output is
in :doc:`/api/index`.

Comment Style
-------------

Public C++ classes, methods, and functions use JavaDoc-style block comments
(``/** ... */``) with ``@`` tags:

.. code-block:: cpp

   /**
    * @brief Framework Buffer for inter-operation data transfer.
    *
    * The Buffer class manages memory allocation and notification callbacks
    * for data flow between Operations in a signal chain.
    *
    * @see OperationBase for how buffers connect operations
    */
   class Buffer {
   public:
       /**
        * @brief Construct a buffer with the given configuration.
        *
        * Allocates memory according to the configuration's total_size().
        *
        * @param init_cfg Buffer dimensions (element count, size, channels)
        */
       Buffer(const BufferConfig &init_cfg);
   };

Common Tags
-----------

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Tag
     - Usage
   * - ``@brief``
     - One-line summary (required for all public symbols)
   * - ``@param``
     - Document each function parameter
   * - ``@return``
     - Document the return value
   * - ``@tparam``
     - Document template parameters
   * - ``@see``
     - Cross-reference related classes/functions (Doxygen symbols only)
   * - ``@note``
     - Important usage notes
   * - ``@warning``
     - Potential pitfalls
   * - ``@attention``
     - Highlighted important information
   * - ``@section``
     - Create named sections within documentation
   * - ``@code{.cpp}`` / ``@endcode``
     - Syntax-highlighted code blocks

File Documentation
------------------

Header-file comments use ``@file`` with structured sections:

.. code-block:: cpp

   /**
    * @file my_header.hpp
    * @brief Short description of the file's purpose
    *
    * @section usage_sec Usage
    *
    * @code{.cpp}
    * #include "my_header.hpp"
    *
    * MyClass obj;
    * obj.doSomething();
    * @endcode
    *
    * @section details_sec Details
    * Longer explanation of the module's behavior, design decisions,
    * or important implementation notes.
    *
    * @note This creates well-structured API documentation with
    * collapsible sections.
    */

Embedded Sphinx References
--------------------------

Embedded RST blocks link C++ API documentation to Sphinx pages:

.. code-block:: cpp

   /**
    * @brief My class description
    *
    * \rst
    * .. seealso::
    *
    *    :doc:`/reference/logging` for configuration details.
    * \endrst
    */

Processing
**********

* The ``\rst`` / ``\endrst`` markers tell Doxygen to pass content through
* Breathe recognizes the ``embed:rst`` marker in the XML output
* Sphinx processes the RST directives and creates proper cross-references

Cross-Referencing Roles
***********************

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Role
     - Usage
   * - ``:doc:`/path/to/page```
     - Link to another documentation page
   * - ``:ref:`label```
     - Link to a labeled section anywhere in docs
   * - ``:cpp:func:`function_name```
     - Link to a documented function
   * - ``:cpp:class:`ClassName```
     - Link to a documented class

Example with Multiple Directives
********************************

.. code-block:: cpp

   /**
    * @brief Advanced filter implementation
    *
    * \rst
    * .. seealso::
    *
    *    - :doc:`/reference/logging` for debug output
    *    - :doc:`/reference/signal-chain-api` for the node lifecycle
    *
    * .. warning::
    *
    *    This API is experimental and may change.
    * \endrst
    */

Doxygen Configuration
---------------------

The project uses multiple Doxyfile configurations under ``doc/``:

* ``Doxyfile.base`` - Shared settings inherited by all groups
* ``Doxyfile.core`` - Core library API (``lib/core``; the ``bm``, ``posix``
  and ``zephyr`` subdirectories are excluded)
* ``Doxyfile.generic`` - Generic implementations (only the files directly in
  ``lib/modules/``; it does not recurse)
* ``Doxyfile.bm`` - NoOS specific implementations (``lib/modules/bm``)
* ``Doxyfile.zephyr`` - Zephyr specific implementations (``lib/modules/zephyr``)
* ``Doxyfile.target`` - Target-specific code (``lib/target``)
* ``Doxyfile.iio`` - Industrial I/O (IIO) framework integration nodes and the
  Zephyr IIO wrapper layer (``lib/modules/iio``)
* ``Doxyfile.profiling`` - Profiling API
  (``lib/modules/profiling/profiling.hpp``), built with
  ``DXRT_PROFILING_ENABLED=1``


Key configuration in ``Doxyfile.base``:

.. code-block:: ini

   # Enable RST embedding for Breathe cross-references
   ALIASES  = "rst=\verbatim embed:rst:leading-asterisk"
   ALIASES += "endrst=\endverbatim"

   # XML output for Breathe (no HTML - Sphinx handles that)
   GENERATE_XML = YES
   GENERATE_HTML = NO


Related
-------

* :doc:`../developer-guide/documentation`: rebuilding and checking API
  output.
* `Doxygen Manual <https://www.doxygen.nl/manual/>`_ and
  `Special Commands <https://www.doxygen.nl/manual/commands.html>`_.
* `Doxygen configuration manual <https://www.doxygen.nl/manual/config.html>`_.
* `Breathe directives <https://breathe.readthedocs.io/en/latest/directives.html>`_.
