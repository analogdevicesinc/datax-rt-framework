.. doc-type: reference; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _coding-standards:

Coding Standards
================

.. description::

   The C++ conventions of the framework: language level, formatting, naming,
   namespaces, error handling, and file headers.

This page records the framework's source-formatting, naming, and error-handling
conventions for contributors. Branch rules, commit messages, and the
static-analysis commands for changed C++ files are in
:doc:`../developer-guide/framework-development`.

C++ Conventions
---------------

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Rule
     - Setting
   * - Language level
     - C++20.
   * - Formatting
     - Four-space indentation and a 100-character line limit, as configured
       in ``.clang-format``.
   * - Member variables
     - Use the ``m_`` prefix.
   * - Namespaces
     - Framework namespaces use ``ADI::dxrt``; internal APIs use ``::detail``.
   * - Error handling
     - Use ``Option<T>`` rather than exceptions.
   * - File headers
     - New files include the BSD-3-Clause SPDX header.

Related
-------

* :doc:`testing`: the testing API and its conventions.
* :doc:`../developer-guide/framework-development`: contributor setup.
