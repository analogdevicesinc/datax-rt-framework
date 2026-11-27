.. doc-type: how-to; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _manage-module-compatibility:

Manage Module Compatibility
===========================

.. description::

   Exclude a module for a target family or SoC, restrict it to subsystems,
   declare its own limits, and find out why a build skipped it.

This guide shows integrators how to control which modules a target builds. The
examples use the family ``acme`` and the SoC ``acme100`` from
:ref:`framework-add-target`. The rules and their layers are explained in
:ref:`about-targets-compatibility`. The keys are in :ref:`compatibility-yaml`.

Prerequisites
-------------

* A target that resolves; see :ref:`verify-soc-target`.
* The id of the module, as ``register_module()`` gives it. Framework modules
  are bare (``gain``); package modules are ``<namespace>::<name>``. See
  :ref:`compatibility-module-ids`.

Exclude a Module for a Family
-----------------------------

#. Add the module to :file:`targets/acme/compatibility.yaml`:

   .. code-block:: yaml

      excluded:
        - gain

#. Configure for any SoC of the family and read the log:

   .. shell::

      $cmake -S path/to/app -B build \
          -DDXRT_TARGET=acme_evk/acme100/m0 -DDXRT_PLATFORM=zephyr

   The log has the line
   ``[gain] skipped: excluded for target acme_evk/acme100/m0 (family acme)``.

The family file is read only from the directory that contains the SoC
directory. A package SoC does not read the framework file
:file:`lib/target/acme/compatibility.yaml`.

Exclude a Module for One SoC
----------------------------

#. Add a :file:`targets/acme/acme100/compatibility.yaml` with the module:

   .. code-block:: yaml

      excluded:
        - biquad

   A non-empty ``excluded`` replaces the family list for this SoC. Repeat the
   family modules that must stay excluded.

#. To build a module that the family excludes, clear the list:

   .. code-block:: yaml

      excluded: []

#. Configure and check that the ``skipped`` line appears, or no longer
   appears, for the module.

To exclude a module on one subsystem only, add
``subsystems.acme100/m0.excluded`` to the SoC file, as in the example of
:ref:`compatibility-yaml`.

Restrict a Module to Subsystems
-------------------------------

#. In the family or SoC file, list the subsystems that may build the module:

   .. code-block:: yaml

      restricted:
        gain: [dsp]

   Write subsystem names, never a full target. See
   :ref:`compatibility-module-ids`.

#. Configure for another subsystem. The log has a line such as
   ``[gain] skipped: restricted to [dsp], current target is
   acme_evk/acme100/m0``.

A ``restricted`` rule works without any ``excluded`` entry.

Declare a Module's Own Limits
-----------------------------

A module can state where it builds, in its ``register_module()`` call:

.. code-block:: cmake

   register_module(
       NAME fast_fir
       SOURCES src/fast_fir.cpp
       REQUIRES_PLATFORM zephyr
       COMPATIBILITY_ARCH xtensa
   )

``REQUIRES_PLATFORM`` lists the platforms that can build the module.
``COMPATIBILITY_ARCH`` lists the architectures. The arch check applies only
when ``DXRT_ARCH`` is set. The arguments are in :ref:`package-layout`.

Configure for another platform or arch. The log has
``[fast_fir] skipped: requires platform zephyr, current target is posix`` or
``[fast_fir] skipped: requires arch xtensa, target is arm``.

Find Out Why a Module Is Not Built
----------------------------------

#. Search the configure log for ``skipped``. Each skip has one
   ``[<id>] skipped: <reason>`` line.

#. Find the summary at the end of module loading. ``dxrt_list_modules()``
   prints ``[DXRT] Registered modules: ...``. When modules were skipped, it
   then prints the header ``[DXRT] Modules skipped due to target compat
   rules:`` and one ``[skipped] <id> — <reason>`` line per skipped module.
   Modules skipped for their platform, such as ``spi`` and ``i2c`` on
   ``posix``, are listed there too, so ``No modules skipped`` is rare.

#. Check the rules without a configure:

   .. shell::

      $datax-rt chain validate path/to/chain.yaml

   A rule match gives an error such as
   ``[c1/gain] excluded from family 'acme'``.

Keep these limits in mind:

* An application that links a skipped module fails at configure with the
  CMake message that the target ``dxrt::gain`` was not found.
* A module is also skipped when a module in its ``MODULE_DEPENDENCIES`` was
  skipped.
* ``chain validate`` skips the check without a message when it cannot find
  the target, so ``OK`` does not prove that the target was found. See
  :ref:`verify-soc-target`.

Related
-------

* :ref:`about-targets-compatibility`: why the rules exist and where they run.
* :ref:`compatibility-yaml`: keys, merge rules, and errors.
* :ref:`package-layout`: the ``register_module()`` arguments.
