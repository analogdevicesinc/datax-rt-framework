..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. doc-type: how-to; audience: app-developer

Alif Ensemble
*************

Use this package to run DataX-RT on the Alif Ensemble E8 DevKit: the onboard
PDM microphones, neural-network inference on the RTSS cores' Ethos-U55 NPUs,
the OV5675 camera on the RTSS-HP core, and Ethernet streaming. The package is
kept out of the framework because it builds on third-party code that is
fetched at configure time.

.. important::

   Build a consuming application, not this directory as a standalone CMake
   project. Select the package before the framework's first initialization.

Contents
--------

* ``modules/``: the nodes, registered in the ``alif`` namespace. The PDM and
  camera nodes use the drivers from ``zephyr/``.

  * Audio: ``AlifPdmNode`` (PDM microphones) and ``LevelSinkNode``.
  * Inference: ``EthosInferenceNode`` (a model on the core's Ethos-U55),
    ``MicroNetVadNode`` (speech gate), ``VadControlNode`` (turns the keyword
    spotter on and off) and ``KwsNode`` (keyword spotter).
  * Camera: ``CameraNode``, ``BayerBinNode`` and ``UdpFrameSinkNode``.
* ``zephyr/``: a Zephyr module that adds the PDM, camera and Ethernet drivers
  to the build. Upstream Zephyr doesn't have them yet, so CMake downloads
  their sources from Alif's repositories at configure time. The
  :dxrt-package-source-file:`drivers README <zephyr/drivers/README.rst>` lists
  what is fetched and from where.
* ``examples/``: ordinary consuming applications for the ``ensemble_e8_dk``
  board.

Use the Package
---------------

The package ID is ``alif``. A consuming application requires it before
``find_package()``:

.. code-block:: cmake

   list(APPEND DXRT_REQUIRED_PACKAGE_IDS alif)
   find_package(DataxRtFramework 0.4 CONFIG REQUIRED)

Set ``DATAX_RT_PACKAGE_PATH`` to this directory when it is not under a
searched ``packages/`` directory. See
:dxrt-source-file:`Package discovery
<doc/reference/environment-variables.rst#package-discovery>` for search
priority.

Examples
--------

Browse the `Example applications`_. When the activated workspace exposes this
package root through ``DATAX_RT_PACKAGE_PATH``, build and run each one from
any directory with ``make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" <example>``.

* `e8_mic`_: capture the two onboard microphones and log their levels.
* `e8_camera`_: detect people in the camera frames on the RTSS-HP's NPU and
  stream the frames and boxes over UDP.
* `e8_mic_vad_kws`_: gate a keyword spotter on the RTSS-HP's NPU with a
  speech detector on the RTSS-HE's NPU.

Documentation
-------------

* `Ethos-U inference`_
* `Configuration variables`_

From the framework checkout, build the package documentation independently:

.. shell::

   $datax-rt package docs --source packages/alif

.. _configuration variables: doc/environment-variables.rst
.. _e8_camera: doc/examples/e8-camera.rst
.. _e8_mic: doc/examples/e8-mic.rst
.. _e8_mic_vad_kws: doc/examples/e8-mic-vad-kws.rst
.. _ethos-u inference: doc/ethos-inference.rst
.. _example applications: doc/examples/index.rst
