.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _about-targets-compatibility:

Compatibility Rules
===================

.. description::

   Compatibility rules let a target say which modules it does not build, so one
   source tree serves all targets.

Not every module runs on every target. A signal-processing module may need
an instruction set that one core lacks, and a driver may exist for one family
only. Compatibility rules let a target say which modules it does not build,
so one source tree serves all targets and a build does not fail on a module
the hardware cannot run.

The model is a denylist. A module is built unless a rule names it. A new
module therefore reaches every target with no change, and a target owner
adds a rule only for a real conflict. A rule either excludes a module or
restricts it to a list of subsystems.

Rules come from layers. Each layer narrows the one before it:

.. mermaid::

   flowchart LR
      Family["Family file<br/>targets/acme/"]
      Soc["SoC file<br/>targets/acme/acme100/"]
      Sub["Subsystem exclusions<br/>in the SoC files"]
      Rules["Rules for one<br/>target"]

      Family --> Soc --> Sub --> Rules

The SoC file replaces the family exclusions and overrides the family
restrictions per module, so a SoC can opt out of a family rule. The
subsystem exclusions are added on top. Only the directory that contains the
SoC directory supplies the family file; a package SoC does not inherit the
framework's family file. The merge rules are in :ref:`compatibility-yaml`.

A module can also state its own limits, with ``COMPATIBILITY_ARCH`` and
``REQUIRES_PLATFORM`` in ``register_module()``. The module owner writes
these, because only the module knows what it needs. The target owner writes
the YAML rules, because only the target knows what it lacks.

The rules are evaluated in two places:

* At configure, the framework's resolver merges the layers and passes the
  result to CMake as ``DXRT_COMPAT_*`` variables. ``register_module()``
  checks each module against them and skips it with a logged reason.
* In ``datax-rt chain validate``, which rejects a node whose module a rule
  excludes. This check is narrower than the build, and it ignores a target
  it cannot find. See :ref:`manage-module-compatibility`.

To change the rules, follow :ref:`manage-module-compatibility`. For the keys,
the check order, and the skip messages, see :ref:`compatibility-yaml`.
