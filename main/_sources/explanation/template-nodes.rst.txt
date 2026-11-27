.. doc-type: explanation; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _template-nodes:

Template Nodes
==============

.. description::

   Why nodes that handle several sample types are header-only C++ templates,
   and how that compares with explicit instantiation in a .cpp file.

Several :term:`nodes <node>` (:doc:`/api/index` entries such as ``CounterNode``,
``SineWaveNode``, and ``ExternalNode``) run over more than one sample type ---
the same ramp, sine, or wrapper logic, operating on ``int16_t``, ``int32_t``,
``float``, or ``double`` samples depending on what a given signal chain
declares. This page explains why those nodes are C++ class templates, and why
they are *header-only* templates rather than the declare-in-header,
define-in-.cpp split used by every other node in the repository. For the
mechanics of writing one, see :doc:`../developer-guide/adding-nodes`.

The Problem: One Node, Several Sample Types
-------------------------------------------

A non-template node (see :doc:`/examples/custom-node`) declares its members in
a header and defines them once in a ``.cpp`` file, which the build compiles
exactly once. That model has no notion of "the same node, but for a different
type". A ``CounterNode<float>`` that produces ``float`` samples and a
``CounterNode<int16_t>`` that produces ``int16_t`` samples share every line of
logic (the ramp math, the parameter parsing, the buffer bookkeeping) and differ
only in ``SampleType``. Writing four near-identical copies by hand is exactly
the kind of duplication C++ templates exist to remove.

Two Ways to Compile a Template
------------------------------

Templates are usually header-only, because the compiler needs to see the full
definition at every call site to instantiate it. The alternative is the C++
*separate compilation model*: the class is declared in the header, its member
functions are defined in the node's ``.cpp``, and an explicit instantiation
list at the bottom names the types the library provides, for example:

.. code-block:: cpp

   template class CounterNode<int32_t>;
   template class CounterNode<uint32_t>;
   template class CounterNode<float>;
   template class CounterNode<double>;

With explicit instantiation, only the types listed in the ``.cpp`` can ever be
used. A consumer that needs ``CounterNode<int16_t>`` when it is not in that
list fails to *link*, not compile, with an "undefined reference" error, and the
fix requires editing the framework's own ``.cpp``, even though the consumer
only wants a different, already-supported kind of sample.

Why Logging Shapes the Choice
-----------------------------

What stands in the way of header-only nodes is not the template mechanics. It
is that every node calls ``DXRT_LOG_INF``/``DXRT_LOG_DBG``/etc., and those
macros need a module identity already bound in scope. A design that binds that
identity once, at file scope, in a single owning ``.cpp`` forces the template
body into that ``.cpp``. The logging wrapper avoids this with a portable
pattern: the header uses each class's ``DXRT_LOG_MODULE_USE`` name, while a
tiny companion ``.cpp`` owns the matching Zephyr ``DXRT_LOG_MODULE_REGISTER``.
That keeps the template implementation header-only without requiring the
template header to own Zephyr
module statics; see :ref:`Header-Only Templates <logging-header-only>` in
:doc:`../user-guide/configure-logging`.

What Header-Only Gets You
-------------------------

These node templates declare *and* define their members entirely in the
header, with no explicit instantiation list. The practical effect:

* Any consumer can use ``CounterNode<int16_t>`` (or any other arithmetic type
  satisfying the class's ``static_assert``) by simply using it; the compiler
  instantiates it on demand, wherever it is needed.
* Supporting a new sample type in a signal chain YAML (adding a
  ``counter-int16``-style alias, see :doc:`../developer-guide/adding-nodes`)
  requires *no* C++ source change in the framework.
* The only companion ``.cpp`` is a non-template Zephyr logging registration; it
  does not contain member definitions or explicit instantiations.

Trade-offs
----------

Neither approach is strictly better; each trades one set of costs for the
other. Header-only is the default for new sample-type-parameterized nodes.

.. list-table::
   :header-rows: 1
   :widths: 20 40 40

   * - Aspect
     - Header-only
     - Explicit instantiation
   * - Compile time
     - Every translation unit that instantiates ``CounterNode<float>``
       compiles that instantiation itself; the linker deduplicates identical
       instantiations through vague/weak linkage, as for any class template.
       Negligible for these three small nodes, not necessarily for a much
       larger algorithm class.
     - Each instantiation is compiled once in the library; the template body
       stays out of every including translation unit.
   * - Supported types
     - Open: any type that satisfies the class's ``static_assert`` compiles.
       The YAML ``aliases:`` list is the only place that enumerates the
       officially supported types; nothing stops a C++ consumer from using an
       alias that was never added there.
     - Closed: the instantiation list documents the supported types and the
       compiler enforces it.
   * - Unsupported type
     - Compiles if the ``static_assert`` holds.
     - Link error ("undefined reference") rather than a compile error.
   * - Adding a type
     - No framework C++ change.
     - Edit the framework's ``.cpp`` instantiation list.

Explicit instantiation remains the right choice when the node's logic is large
enough that per-consumer recompilation would be a real build-time cost, or when
the compiler, not just the YAML schema, should enforce a closed set of
supported types.

Related
-------

* :doc:`../developer-guide/adding-nodes`: the how-to for writing a new
  template node.
* :ref:`Header-Only Templates <logging-header-only>` in
  :doc:`../user-guide/configure-logging`: the logging behavior this pattern
  depends on.
* :doc:`build-system`: how modules are registered as CMake targets.
* ``lib/modules/counter_node.hpp``: the reference implementation.
