.. doc-type: landing; audience: app-developer

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _alif-example-applications:

Example Applications
====================

These applications run on the Alif Ensemble E8 DevKit (``ensemble_e8_dk``).
Each example is its own CMake project under ``examples/`` in this package,
with its own tutorial. When ``DATAX_RT_PACKAGE_PATH`` contains this package's
root directory, run an example from the activated workspace with
``make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" <example>``. The tutorials keep the
direct CMake and flash commands in collapsed Advanced blocks.

.. list-table::
   :widths: 25 25 50
   :header-rows: 1

   * - Example
     - Core(s)
     - Description
   * - :ref:`e8_mic <alif-example-e8-mic>`
     - RTSS-HP
     - Captures the two onboard PDM microphones and logs their levels
   * - :ref:`e8_camera <alif-example-e8-camera>`
     - RTSS-HP, plus the PC viewer
     - Captures OV5675 camera frames, detects people in them on the RTSS-HP's
       Ethos-U55, and streams the frames and boxes over UDP to a viewer script
       on the PC; see :doc:`../ethos-inference`
   * - :ref:`e8_mic_vad_kws <alif-example-e8-mic-vad-kws>`
     - RTSS-HE + RTSS-HP, linked by ShmLink
     - A speech gate on the RTSS-HE's Ethos-U55 turns on a keyword spotter
       on the RTSS-HP's Ethos-U55; see :doc:`../ethos-inference`

.. toctree::
   :hidden:

   e8-mic
   e8-camera
   e8-mic-vad-kws
