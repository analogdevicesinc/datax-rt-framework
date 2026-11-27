.. doc-type: how-to; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _verify-soc-target:

Verify a SoC Target
===================

.. description::

   Confirm with a CMake configure that a SoC target you added resolves,
   without hardware, and fix the common failures.

This guide shows contributors and integrators how to confirm, without
hardware, that a :term:`target` you added resolves. Use it after
:ref:`framework-add-target` or :ref:`package-add-target`. The examples use the
target ``acme_evk/acme100/m0``.

For the target model and the choice between framework and package targets,
see :ref:`about-targets`. For descriptor lookup and build selection, see
:ref:`target-resolution`.

Prerequisites
-------------

* The target files from :ref:`framework-add-target` or
  :ref:`package-add-target`.
* An activated workspace (see :doc:`/user-guide/workspace/activate-workspace`),
  which provides CMake and the framework search path.
* For an external package target, the variables of
  :ref:`framework-add-target`.
* An application for the platform of the target, such as one of the
  framework's :file:`examples/`.

Steps
-----

#. Configure the application for the target:

   .. shell::

      $cmake -S path/to/app -B build \
          -DDXRT_TARGET=acme_evk/acme100/m0 -DDXRT_PLATFORM=zephyr

   Set ``DXRT_PLATFORM`` to the platform of your target. The board segment
   ``acme_evk`` is a placeholder: the Zephyr command succeeds only when that
   segment names a board Zephyr knows.

Verify
------

The configure ends with ``Configuring done`` and ``Generating done``. The log
shows the target and the SoC directory that the build resolved, which is in
your package for a package target:

.. code-block:: text

   [DXRT] Target:  acme_evk/acme100/m0
   [DXRT] SoC dir: <package>/targets/acme/acme100

A descriptor error stops the configure with
``Build configuration resolution failed for '<target>' / '<platform>'`` and
the message; they are in :ref:`soc-yaml-validation-errors`.

.. note::

   ``datax-rt chain validate`` does not replace the configure. It skips a
   target whose SoC it cannot find or read without a message. Where it
   looks is in :ref:`package-discovery-cli`. It does report a SoC that two
   directories provide.

Fix Common Failures
-------------------

The table lists the failures you meet at this step. All other messages of
``soc.yaml`` are in :ref:`soc-yaml-validation-errors`, and the ``family``
rules are in :ref:`soc-yaml`.

.. list-table::
   :header-rows: 1
   :widths: 30 30 40

   * - Message
     - Cause
     - Fix
   * - ``SoC 'acme100' is provided by multiple directories: ...``
     - Two directories in the framework and the discovered packages have
       the same SoC name.
     - Rename one SoC directory, or remove the package that duplicates it
       from discovery.
   * - ``No soc directory named 'acme100' found under: ...``
     - No discovered target root has a directory ``acme100`` with a
       ``soc.yaml``.
     - Check the directory name and the target identifier, and make sure
       the package is discovered; see :ref:`framework-add-target`.
   * - ``no subsystem matching 'm0' found in 'subsystems'``
     - ``soc.yaml`` has no subsystem for the last segment of the target.
     - Add the subsystem, or fix the target identifier.
   * - ``Board 'acme_evk' is not declared under <dir>; available boards:
       ...``
     - The board directory is missing, or has no ``board.yaml``.
     - Create the board directory named after the board segment of the
       target, with a ``board.yaml``; see
       :ref:`target-directory-board-descriptor`.
   * - ``Target 'acme_evk/acme100/m0': board 'acme_evk' does not support
       subsystem 'm0'; supported: ...``
     - The board's ``board.yaml`` does not list the subsystem.
     - Add the subsystem to ``board.yaml``, or fix the target identifier.

Next Steps
----------

* :ref:`testing-target-support`: target test support.
* :ref:`package-add-example`: build an example for the target.
* :ref:`reference-target-descriptors`: the keys and files of a target.
* :ref:`about-targets`: the target model and the four placements.
