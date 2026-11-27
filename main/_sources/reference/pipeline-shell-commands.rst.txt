.. doc-type: reference; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _pipeline-shell-commands:

Pipeline Shell Commands
=======================

.. description::

   Synopsis and effect of each dxrt shell command, how nodes and chains are
   selected, and what the shell reports.

The ``dxrt`` commands of :cpp:class:`ADI::dxrt::PipelineShell` control chains,
node parameters, and output taps on the parent host's Zephyr console; this page
is for application developers. To
install the shell and run an example session, follow :ref:`pipeline-shell`.

Command Syntax
--------------

``dxrt`` displays help; ``dxrt <command> -h`` displays command-specific
help. Tab completion supports chain names.

.. list-table::
   :widths: 14 36 50
   :header-rows: 1

   * - Command
     - Synopsis
     - Effect
   * - ``chains``
     - ``dxrt chains [<chain|all> [<state>]]``
     - List chains with their state and hosts, show one, or set the state of
       one or all. States: ``unloaded``, ``idle``, ``paused``, ``running``.
       Intermediate states are stepped through.
   * - ``nodes``
     - ``dxrt nodes [<chain>]``
     - List the nodes of every chain (or one) in signal order, with their host
       and params.
   * - ``param``
     - ``dxrt param <node> [<param> [<value> [<channel>]]]``
     - List a node's params, get one, or set it. ``<channel>`` sets one channel
       of a per-channel param; without it, the node decides (usually all
       channels).
   * - ``tap``
     - ``dxrt tap [<node> | none]``
     - Show the tapped node, tap a node's output, or clear the tap.

Chains are selected by name or ID. ``<node>`` is a node name or ID; the chain
is found from the node. Prefix it as ``<chain>/<node>`` only when it's
ambiguous: several chains have it, or a name is shared within a chain (then use
``<chain>/<id>``).

Numeric arguments are tried as IDs first. A chain or node with a numeric
name can therefore be selected only by its ID.

Availability
------------

Node names and parameters are available only after a chain is loaded. An
unloaded chain lists node IDs and hosts only; ``param`` requests that the
chain be loaded first with ``dxrt chains <chain> idle``.

Only one ``PipelineShell`` instance may exist at a time. ``dxrt tap`` requires
a tap node initialized through ``pm->init_tap(...)``.

Reported State
--------------

Remote hosts report no convergence. ``dxrt chains`` therefore shows the last
requested state, not confirmation of the state reached by every host. The
``(requested)`` suffix on state changes and ``(sent)`` suffix on parameter
writes indicate requests rather than confirmation.

Related
-------

* :ref:`pipeline-shell`: install the shell and run an example session.
* :doc:`pipeline-runtime`: the chain states and the runtime behind them.
