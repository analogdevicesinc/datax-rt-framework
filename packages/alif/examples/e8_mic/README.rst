.. doc-type: tutorial; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

E8 DevKit PDM Microphones
=========================

This example captures the two onboard microphones of the Alif Ensemble E8
DevKit on the RTSS-HP core and logs their level:

.. mermaid::

   flowchart LR
       mic["Mic: PDM channels 4, 5"] --> level["Level: RMS, peak, DC"]
       classDef hp_host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       class mic,level hp_host
       linkStyle default stroke:#64748b,stroke-width:2px

An IIO server on UART4 can tap any node's output, for example to watch the
microphones in Scopy.

Requirements
------------

* An activated `workspace`_ with the Alif toolchain.
* An E8 DevKit connected through its onboard J-Link.

Build and Run
-------------

From any directory in the activated workspace, build and flash the HP image:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_mic

.. tip::

   To list all available targets for this example, run:

   .. shell::

      $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" e8_mic-help

``dxrt_flash`` writes the HP image through the Secure Enclave. The A32 and HE
cores boot the toolkit's stubs.

.. collapsible:: Advanced: Build and flash with CMake directly

   From the example directory:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/packages/alif/examples/e8_mic"
      $cmake -S . -B build
      $cmake --build build
      $cmake --build build --target dxrt_flash

Expected Output
---------------

The console runs over SEGGER RTT. Stream it with the board script and the
workspace build directory:

.. shell::

   $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" "$DATAX_RT_FRAMEWORK_ROOT/build/hp-e8-mic"

.. collapsible:: Advanced: View the direct-CMake build

   When you used the Advanced CMake route, pass its local ``build`` directory
   from the example directory:

   .. shell::

      $"$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk/scripts/rtt-view.sh" build

Once a second, it logs one line per microphone and the sample rate:

.. code-block:: text

   ch0 rms ... ac ... peak ... dBFS dc ... clip 0
   ch1 rms ... ac ... peak ... dBFS dc ... clip 0
   ... Hz measured, 2 channels

To see the signal, connect Scopy to UART4 and tap the ``Mic`` node.

Parameters
----------

The mic node's parameters are in |src/host_config.hpp|:

* ``channels``: PDM channels to capture, ``;``-separated. The DevKit's
  microphones are ``4;5``.
* ``num_samples``: samples per channel in each block.
* ``mode``: the PDM mode (``PDM_MODE_*`` in ``pdm_alif.h``); ``1`` is voice,
  8 kHz.

.. source-link-targets

.. |src/host_config.hpp| replace:: `src/host_config.hpp <src/host_config.hpp>`__
.. _workspace: ../../../../doc/user-guide/workspace/activate-workspace.rst
