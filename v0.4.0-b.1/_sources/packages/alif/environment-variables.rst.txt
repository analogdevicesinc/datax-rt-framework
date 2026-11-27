.. doc-type: reference; audience: integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _alif-configuration:

Configuration Variables
=======================

These settings apply to builds for the Alif Ensemble E8 DevKit. The defaults
work in an activated workspace with network access; change them to build
offline, use a mirror, or pick a J-Link.

The framework's own variables, including :envvar:`WORKSPACE`,
:envvar:`DXRT_VENV` and :envvar:`ALIF_SETOOLS_DIR`, are in the
:dxrt-source-file:`framework reference
<doc/reference/environment-variables.rst>`.

CMake Cache Variables
---------------------

Pass these with ``-D<name>=<value>`` at configure time, or set them in a
preset's ``cacheVariables``. They are not read from the environment.

Ethos-U models
^^^^^^^^^^^^^^

Used by ``alif_ethos_models()``; see :doc:`ethos-inference`.

.. envvar:: DXRT_ETHOS_MODEL_DIR

   Directory with the ``.tflite`` models to compile for the Ethos-U NPUs.
   Defaults to ``$WORKSPACE/ethos_models``, or to empty when
   :envvar:`WORKSPACE` isn't set.

.. envvar:: DXRT_VELA

   Path of the ``vela`` executable. By default the build looks in the
   ``bin/`` directory of :envvar:`DXRT_VENV`, then of ``$WORKSPACE/.venv``,
   then on ``PATH``. The workspace installs Vela from the package's
   ``packages/alif/requirements.txt``.

Alif driver sources
^^^^^^^^^^^^^^^^^^^

The package fetches the Alif drivers that upstream Zephyr lacks at configure
time. To build offline, point these at local checkouts at the pinned commits.
The files are then copied instead of downloaded:

.. envvar:: DXRT_ALIF_ZEPHYR_DIR

   Checkout of Alif's Zephyr fork (``alifsemi/zephyr_alif``).

.. envvar:: DXRT_ALIF_SDK_DIR

   Checkout of Alif's SDK (``alifsemi/sdk-alif``).

.. envvar:: DXRT_ALIF_ZEPHYR_MAIN_DIR

   Checkout of Zephyr main (``zephyrproject-rtos/zephyr``).

To download from a mirror, set these base URLs. Files are fetched from
``<url>/<commit>/<path>``:

.. envvar:: DXRT_ALIF_ZEPHYR_URL

   Raw files of Alif's Zephyr fork. Defaults to
   ``https://raw.githubusercontent.com/alifsemi/zephyr_alif``.

.. envvar:: DXRT_ALIF_SDK_URL

   Raw files of Alif's SDK. Defaults to
   ``https://raw.githubusercontent.com/alifsemi/sdk-alif``.

.. envvar:: DXRT_ALIF_ZEPHYR_MAIN_URL

   Raw files of Zephyr main. Defaults to
   ``https://raw.githubusercontent.com/zephyrproject-rtos/zephyr``.

Environment Variables
---------------------

The board's ``flash.sh`` reads these from the environment:

.. envvar:: ALIF_JLINK_SN

   Serial number of the J-Link to flash and reset through. Needed only when
   more than one J-Link is attached; ``flash.sh`` then stops and lists the
   serial numbers it found.

``flash.sh`` also needs :envvar:`ALIF_SETOOLS_DIR`, the Alif Security Toolkit
directory. Workspace activation exports it.
