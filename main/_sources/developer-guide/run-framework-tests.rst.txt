.. doc-type: how-to; audience: contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _run-framework-tests:

Run Framework Tests
===================

.. description::
   Run the framework's host unit and integration tests, select single cases,
   and run the CMake behavior tests, with the result to expect from each.

Use these steps to run the framework's host unit and integration tests, select
individual cases, or run the CMake behavior tests. Test APIs, validators,
target-specific hooks, and source locations are documented in
:doc:`../reference/testing`.

Prerequisites
-------------

* A framework checkout; run the commands from its root directory.
* CMake 3.31 or later, Ninja, and a C++20 compiler for the host tests; see
  :ref:`framework-development`.

.. _run-framework-tests-host:

Run the Host Test Suite
-----------------------

From the framework root, set the checkout variable and run the Linux workflow:

.. shell::

   $export DATAX_RT_FRAMEWORK_ROOT="$PWD"
   $cmake --workflow --preset tests-linux

The workflow configures, builds, and runs the unit and integration tests with
the host compiler. ``make sdk-test`` in a :cim:`CIM <#>` workspace runs the
same workflow.

You see the configure step report ``Build files have been written to`` the
``build/tests-linux`` directory, the build run to completion, and CTest end
with:

.. code-block:: text

   100% tests passed, 0 tests failed out of 833

The test count changes as tests are added; what matters is ``0 tests failed``.
A failing case prints its output because the test preset enables
``outputOnFailure``.

Run an Individual Test Case
---------------------------

On the host, each ``TEST_CASE`` is registered as a CTest entry under its plain
name. Pass a regular expression to ``ctest`` to select cases:

.. shell::

   $ctest --test-dir build/tests-linux -R '^stringview_parse$' --output-on-failure

You see one test run and the summary ``100% tests passed, 0 tests failed out
of 1``. If the expression matches no case, CTest reports ``No tests were
found!!!``.

Run CMake Behavior Tests
------------------------

The CMake behavior suites check results observable outside the process, such as
``FATAL_ERROR`` diagnostics and targets defined by ``find_package()``. Run the
workflow from the framework root; the second command selects the
package discovery cases:

.. shell::

   $cmake --workflow --preset cmake-tests-linux
   $ctest --test-dir build/cmake-tests-linux -R '^package_discovery\.' --output-on-failure

The workflow configures the ``cmake-tests-linux`` preset and runs every CMake
behavior test; it does not build the runtime. You see a CTest summary ending
with ``100% tests passed, 0 tests failed``. The ``noos`` test
downloads sources and can take several minutes. The second command runs only
the ``package_discovery.*`` tests and ends with ``0 tests failed``.
Case names have the form ``<suite>.<case>``; list them with
``ctest --test-dir build/cmake-tests-linux -N``.

Run Embedded Tests
------------------

Embedded test presets belong to the source package that provides the target;
use that package's instructions to build and run them. Target-specific test
support is described in :ref:`testing-target-support`, and package
identification is covered by :ref:`package-documentation`.

Next Steps
----------

* :doc:`framework-development`: set up a contributor checkout and build.
* :doc:`../reference/testing`: test framework, validators, and target-specific
  hooks.
* :doc:`adding-nodes`: add a node and test it.
