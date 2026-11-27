.. doc-type: how-to; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _pipeline-shell:

Control a Pipeline from the Zephyr Shell
========================================

.. description::

   Add the dxrt command to the Zephyr shell of a firmware build, then list
   and control chains, nodes, and params from its console.

This guide is for application developers who run a :term:`pipeline` on
Zephyr. :cpp:class:`ADI::dxrt::PipelineShell` adds a ``dxrt`` command to the
`Zephyr shell`_. From the console of the parent host you can list chains and
set their state, inspect nodes, get and set node params, and tap a node's
output, without rebuilding the firmware.

.. _zephyr shell: https://docs.zephyrproject.org/latest/services/shell/index.html

Prerequisites
-------------

* A Zephyr application whose parent :term:`host` creates a
  :cpp:class:`ADI::dxrt::PipelineManager` and calls its ``poll()``.
* A board UART, or another shell backend, that no IIO server uses.
* A way to open the board's serial console.

Steps
-----

Enable the Shell
****************

The shell runs on the **parent host**, the one that owns the
:cpp:class:`ADI::dxrt::PipelineManager`.

#. Link the module in the example's ``CMakeLists.txt``:

   .. code-block:: cmake

      target_link_libraries(app PRIVATE dxrt::pipeline_shell)

#. Enable the shell in Kconfig (``prj.conf`` or the board ``.conf``):

   .. code-block:: kconfig

      CONFIG_SHELL=y
      CONFIG_SHELL_BACKEND_SERIAL=y
      CONFIG_SHELL_BACKEND_SERIAL_API_INTERRUPT_DRIVEN=y

   Other backends (``CONFIG_SHELL_BACKEND_RTT``, ``_TELNET``, ...) work too;
   the commands don't depend on the backend. The structured ``dxrt`` help needs
   ``CONFIG_SHELL_HELP``, which is on by default.

#. Pick the shell UART in the board's devicetree overlay:

   .. code-block:: devicetree

      / {
          chosen {
              zephyr,shell-uart = &uart0;
          };
      };

   .. warning::

      Don't put the shell on the same UART as an IIO server: the two protocol
      streams corrupt each other once an IIO client connects.

#. Create one ``PipelineShell`` next to the manager, and keep calling
   ``poll()`` from the manager's owning thread. Commands run on the shell
   thread and call the manager directly, so nothing else is needed in the main
   loop:

   .. code-block:: cpp

      #include "modules/zephyr/pipeline_shell.hpp"

      auto pm = create_pipeline_manager(PIPELINE, atl::move(factory), routes);
      PipelineShell shell(*pm, PIPELINE);

      while (true) {
          pm->poll();
          Thread::sleep_us(10);
      }

   Only one ``PipelineShell`` may exist at a time. ``dxrt tap`` additionally
   needs a tap node, set up with ``pm->init_tap(...)`` before the loop.

Verify
------

#. Build and run the firmware, then open the parent host's shell console.

#. Enter ``dxrt``. Help lists ``chains``, ``nodes``, ``param``, and ``tap``.
   If structured help is unavailable, check ``CONFIG_SHELL_HELP``.

Use the Shell
-------------

#. Enter ``dxrt chains`` to find the chain name or ID. If the chain is
   unloaded, load it with ``dxrt chains <chain> idle`` before reading params.

#. Use the commands below with your own chain and node names. The example
   assumes a loaded ``ToneChain`` with nodes on three hosts: a tone source,
   a gain stage, and a UART sink. Skip the tap commands unless you initialized
   a tap node.

Full syntax, selection rules, and output limits are in
:ref:`pipeline-shell-commands`. Do not treat ``(requested)`` or ``(sent)`` as
confirmation that a remote host reached the requested state or applied a
parameter.

.. shell::
   :caption: Zephyr shell session

   $dxrt chains
     ID  CHAIN      STATE     HOSTS
      0  ToneChain  running   core0, core1, core2
   $dxrt chains ToneChain paused
    ToneChain: running -> paused (requested)
   $dxrt nodes
    ToneChain (paused)

      8  SOURCE  host core0
           enable        1
           frequency_hz  440
      6  GAIN    host core1
           scale_linear  1.0
     11  SINK    host core2
           (no params)
   $dxrt param GAIN scale_linear 2.5
    GAIN.scale_linear: 1.0 -> 2.5 (sent)
   $dxrt param GAIN
    ToneChain/GAIN (6, host core1)
      scale_linear  2.5
   $dxrt param 0/6 scale_linear 0.5 0
    GAIN.scale_linear: 2.5 -> 0.5 (sent)
   $dxrt chains 0 running
    ToneChain: paused -> running (requested)
   $dxrt tap GAIN
    tapping ToneChain/GAIN (6)
   $dxrt tap none
    tap cleared

Next Steps
----------

* :ref:`pipeline-shell-commands`: command syntax, selection rules, and output
  limits.
* :doc:`profile-an-application`: capture a trace of the running pipeline.
