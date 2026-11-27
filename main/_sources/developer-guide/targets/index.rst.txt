.. doc-type: landing; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _how-to-targets:

Targets
=======

.. description::

   Add a SoC target to the framework or to a package, check that it
   resolves, and control which modules it builds.

These guides are for developers who add hardware that a build selects with
:envvar:`DXRT_TARGET`. Choose the route by who owns the target. The first
guide ends with a target that configures a build. If you have never added a
target, do :ref:`tutorial-first-target` first.

Add a Target
------------

:ref:`framework-add-target` covers four placements: in the framework, in a
package inside the framework, in an external package, and in a standalone
folder. Tabs in the page (Framework, Package, Standalone folder) pick the
route.

After You Add a Target
----------------------

* :ref:`verify-soc-target`: confirm that the target resolves.
* :ref:`add-a-toolchain-variant`: add a toolchain variant to the framework
  when none fits the SoC.
* :ref:`manage-module-compatibility`: exclude or restrict modules for a
  family, SoC, or subsystem, and find out why a module is skipped.

Not Here
--------

* How targets and their placements work: :ref:`about-targets`.
* Keys and files: :ref:`reference-target-descriptors`.
* An error message: :ref:`soc-yaml-validation-errors`.
* A workspace target, selected with ``cim init --target``: the
  :term:`workspace target` entry in the glossary.

.. toctree::
   :hidden:

   Add a Target <add-a-target>
   Verify a SoC Target <verify-a-target>
   Add a Toolchain Variant <add-a-toolchain-variant>
   Manage Module Compatibility <manage-module-compatibility>
