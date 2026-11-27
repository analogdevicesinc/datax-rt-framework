.. doc-type: landing; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

DataX-RT Framework
==================

|ci-workspace| |zephyr| |noos| |posix|

.. prerelease-notice-start

.. warning::

   This is a pre-release (Beta) for evaluation only. It is not for
   production use, and the API may change without notice.

.. prerelease-notice-end


About
-----

.. about-start

DataX-RT Framework provides a stable, real-time software framework that is
reusable, scalable, and adaptable across ADI product lines. It implements a
signal-chain processing model where data flows through configurable nodes and
operations, abstracting hardware-specific details behind portable platform
layers.

Key characteristics:

* **Reusable**: common building blocks (buffers, executors, chains) reduce
  per-project development effort.
* **Portable**: platform layers support POSIX/Linux, Zephyr RTOS, and
  bare-metal (No-OS), so the same application logic runs on the MAX32690 and on
  targets contributed by extension packages with minimal changes.
* **Extensible**: custom nodes, operations, and target-specific optimizations
  plug into the framework without modifying its core.

.. about-end

Documentation
-------------

The full documentation, including tutorials, user and developer guides,
explanation, and reference, is available in the `GitHub documentation`_.

Getting Help
------------

For questions and technical support, please visit the `EngineerZone
<https://ez.analog.com/>`_ community forum.

.. license-start

Licensing
---------

DataX-RT Framework is licensed under the |license|.

.. license-end

.. |license| replace:: `BSD 3-Clause License <LICENSE.rst>`__

.. |ci-workspace| image::
   https://github.com/analogdevicesinc/datax-rt-framework/actions/workflows/cim.yml/badge.svg?branch=main
   :alt: CIM Workspace CI status on main
   :target: https://github.com/analogdevicesinc/datax-rt-framework/actions/workflows/cim.yml?query=branch%3Amain
.. |zephyr| image::
   https://img.shields.io/badge/Zephyr-6C3FB5
   :alt: Zephyr
   :target: https://github.com/zephyrproject-rtos/zephyr
.. |noos| image::
   https://img.shields.io/badge/no--OS-00A3E0
   :alt: no-OS
   :target: https://github.com/analogdevicesinc/no-OS
.. |posix| image::
   https://img.shields.io/badge/POSIX-0071C5
   :alt: POSIX
   :target: https://pubs.opengroup.org/onlinepubs/9799919799/mindex.html

.. _GitHub documentation:
   https://analogdevicesinc.github.io/datax-rt-framework/main/
