.. doc-type: reference; audience: app-developer, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _signal-chain-api:

Signal Chain API
================

.. description::

   The node lifecycle, buffer configuration and data operations, and parameter
   value shapes of a signal chain.

This page lists the :term:`node` lifecycle, :term:`buffer` configuration and
data operations, and parameter value shapes used by a :term:`signal chain`, for
application developers and contributors. For the concepts behind them, see
:doc:`../explanation/signal-chain`; for complete declarations, see the
generated :doc:`../api/framework/core` API reference.

.. _signal-chain-api-lifecycle:

Node Lifecycle
--------------

A node derives from ``ADI::dxrt::Node`` (``lib/core/node.hpp``). The segment
drives these virtual methods according to its ``SegmentState``
(``lib/core/pipeline_types.hpp``):

.. list-table::
   :header-rows: 1
   :widths: 20 30 50

   * - Method
     - State transition
     - Contract
   * - ``configure(input, params)``
     - ``LOADED → IDLE``
     - Adopts the upstream input buffer, allocates the output buffer, and
       applies initial parameters.
   * - ``start()``
     - ``IDLE → PAUSED``
     - Allocates or initializes per-run algorithm state.
   * - ``resume()``
     - ``PAUSED → RUNNING``
     - Begins or re-arms active processing.
   * - ``poll()``
     - Repeated while ``RUNNING``
     - Reads input, processes, and writes output.
   * - ``pause()``
     - ``RUNNING → PAUSED``
     - Suspends processing without releasing per-run state.
   * - ``stop()``
     - ``PAUSED`` or ``RUNNING`` → ``IDLE``
     - Releases per-run state allocated by ``start()``.

The base class implements defaults for all lifecycle methods. Its default
``configure`` adopts the input and allocates an output buffer with the same
configuration; it therefore expects a non-null input. A source node, whose
input is null, must override ``configure`` to create its own output buffer.
The default ``start``, ``resume``, ``poll``, ``pause``, and ``stop`` are empty.
Nodes are constructed with a ``NodeId`` and name, are non-copyable and
non-movable, and are owned through ``atl::UniquePtr<Node>``.

.. _signal-chain-api-buffer:

Buffers and Layouts
-------------------

``Buffer`` (``lib/core/buffer.hpp``) owns a flat ``uint8_t`` allocation. Its
``BufferConfig`` has these fields:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Field
     - Meaning
   * - ``elements_per_channel``
     - Number of elements in each channel.
   * - ``element_size``
     - Size of one element in bytes.
   * - ``channels_count``
     - Number of channels; defaults to ``1``.
   * - ``layout``
     - ``BufferLayout::Interleaved`` or
       ``BufferLayout::Deinterleaved``; defaults to deinterleaved.

``BufferConfig::interleaved<T>(...)`` and
``BufferConfig::deinterleaved<T>(...)`` set ``element_size`` from ``sizeof(T)``
and set the corresponding layout. The derived sizes are available through
``total_size()``, ``channel_size()``, and ``elements()``.

The layouts arrange samples differently:

* **Deinterleaved:** samples are contiguous within each channel.
* **Interleaved:** channel samples alternate for each element position.

``channel_stride()`` returns the byte distance between consecutive elements of
a channel: ``element_size`` for deinterleaved data and
``channels_count * element_size`` for interleaved data.
``channel_offset(ch)`` returns the start of a channel. ``channel_begin<T>(ch)``
and ``channel_end<T>(ch)`` provide a strided ``ChannelIterator<T>`` for either
layout. ``channel_data<T>(ch)`` returns a ``T*`` only for deinterleaved data;
it returns null for interleaved data.

The buffer fill-state operations are:

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Operation
     - Effect
   * - ``is_filled()`` / ``is_empty()``
     - Query the fill state.
   * - ``filled()``
     - Marks the buffer as containing produced data.
   * - ``empty()``
     - Zeroes the buffer and marks it empty.
   * - ``fill_from(other)``
     - Copies an equally sized buffer and marks it filled.
   * - ``set_full_notifier()`` / ``set_empty_notifier()``
     - Register ``BufferNotify`` callbacks ``buffer_full()`` and
       ``buffer_empty()`` for the corresponding state transitions.

Buffers are passed as ``RcBuffer`` (``atl::RcPtr<Buffer>``), a non-atomic
reference-counted handle. ``Buffer`` is move-only. ``to_interleaved(dst)`` and
``to_deinterleaved(dst)`` convert contents into ``dst`` with the requested
layout.

.. _signal-chain-api-parameters:

Parameters and Node Information
-------------------------------

A node declares supported values through ``get_params()``, which returns a
span of ``DynamicParameter``. The descriptor contains a name and a
``DynamicParameterType``:

* ``PerNode`` — one value applies to the whole node.
* ``PerChannel`` — one value applies to each channel.

A ``ParameterValue`` contains ``String name``, ``String value``, and an
optional ``ChannelIndex`` (empty for ``PerNode``, present for ``PerChannel``).
Initial values are passed to ``configure`` as
``atl::Span<const ParameterValue>``. Runtime ``set_param(name, value,
ch_index)`` updates one value; ``get_param(name, ch_index)`` returns its current
string value. The segment retains parameter values across reconfiguration. A
value with no channel replaces any per-channel values for that parameter.

``NodeInfo`` and ``ParamInfo`` (``lib/core/pipeline_types.hpp``) represent
introspection data. ``ParamInfo::values`` contains one value for a per-node
parameter or ``channels_count`` values for a per-channel parameter. See
:doc:`../explanation/threading` for how the runtime publishes node information.

Related
-------

* :doc:`../explanation/signal-chain`: the concepts behind the interfaces.
* :doc:`../api/framework/core`: the generated declarations.
* :doc:`../examples/custom-node`: a tutorial that builds a node.
