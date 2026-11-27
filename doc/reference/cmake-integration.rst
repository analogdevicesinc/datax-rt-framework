.. doc-type: reference; audience: app-developer, integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _reference-cmake-integration:

CMake Integration
=================

.. description::

   Look up the CMake inputs, host-target rules, configure-time lifecycle and
   module target names that an application uses to build against the framework.

This page lists how an application selects a :term:`target` and loads the
framework from CMake, for application developers, integrators, and
contributors. The reasons behind the lifecycle are in
:doc:`../explanation/build-system`; the layout of the source tree is in
:doc:`../explanation/repository-layout`.

Build Variables
---------------

Applications select ``DXRT_TARGET`` and ``DXRT_PLATFORM`` as CMake inputs;
their environment forms are documented under :envvar:`DXRT_TARGET` and
:envvar:`DXRT_PLATFORM`, and the accepted identifier forms are in
:ref:`soc-yaml-target-identifier`. Target resolution sets the CMake output
``DXRT_TARGET_SUBSYSTEM`` to the subsystem segment, such as ``m0`` for
``acme_evk/acme100/m0``; it is not an environment input.

.. _cmake-build-directories:

Build Directories
-----------------

CMake binds a binary directory (the path passed with ``-B``) to one source
directory and one generator. Reusing that directory for a different project,
generator, target, or toolchain can fail with a cache mismatch or retain values
from the previous configuration. Configure a project with:

.. shell::

   $cmake -S . -B build
   $cmake --build build

The configure command does not force a generator, so it uses CMake's normal
platform default or the generator selected by :envvar:`CMAKE_GENERATOR`. The
repository development container sets that variable to ``Ninja`` to match the
``generator`` field in the checked-in presets, while standalone users remain
free to use their system default.

The repository's presets are optional development shortcuts, not a separate
build system. Run a preset from the directory that owns its
:file:`CMakePresets.json`. For example:

.. shell::

   $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/host_posix"
   $cmake --workflow --preset host-posix

The framework root exposes workflows for framework projects and tests only.
Example and package presets stay with the CMake project that owns them. The
workspace Make targets and corresponding preset configure the same source
project into the same binary directory, so there is no separate ``build/make``
layout. Their generators also match in the development container. On another
system, set :envvar:`CMAKE_GENERATOR` to the preset generator or reset the
binary directory before changing entry points.

Use distinct binary directories for configurations that should coexist. When
reusing a binary directory for a different source, generator, or cached input,
reset it first. The explicit choices, in order of preference, are:

* delete the directory and configure it again;
* run the example's ``<name>-clean`` or workspace
  ``sdk-clean DXRT_EXAMPLE=<name>`` target; or
* run ``cmake --fresh -S . -B <binary-dir>`` for a plain configure, or
  ``cmake --fresh --preset <name>`` before the matching preset build.

``--fresh`` removes CMake's cache files but keeps other build output that the
generator still considers safe. Do not add a fresh configure to every build:
normal configure and build commands should remain incremental. A reset is for
an intentional source, generator, target, toolchain, package-path, or
build-option change.

Host Targets
------------

A host target names a CPU architecture, not a board. Each architecture has a
descriptor in ``lib/target/host/<arch>/soc.yaml``, and every architecture shares
the family rules in ``lib/target/host/compatibility.yaml``. ``host`` selects the
architecture of the machine running CMake and ``host/<arch>`` selects one
explicitly; see :ref:`soc-yaml-target-identifier` for the forms and aliases.

The target resolver publishes ``DXRT_BUILD_ARCH`` and ``DXRT_ARCH``, and a
default ``DXRT_TOOLCHAIN_PREFIX`` derived from them; the rule is in
:ref:`soc-yaml`, and the toolchain selection is in :ref:`toolchains-selection`.
An empty prefix does not prove that a build is native: the descriptor may
simply have no default triplet, and resolution still succeeds so the
application can provide its own toolchain. Adding an architecture means adding
a descriptor, not changing the resolver.

.. _cmake-build-lifecycle:

Build Lifecycle
---------------

An application sets ``DXRT_PLATFORM`` and ``DXRT_TARGET``, calls
``find_package(DataxRtFramework)``, and only then calls ``project()``:

.. code-block:: cmake

   set(DXRT_PLATFORM "zephyr")
   set(DXRT_TARGET "<board>/<soc>/<subsystem>" CACHE STRING "")
   find_package(DataxRtFramework 0.4 CONFIG REQUIRED)
   project(my_app LANGUAGES C CXX)

The call resolves the build once into a registry that stays fixed for the
configure run, then activates the runtime:

* Zephyr: ``BOARD`` defaults to the target's Zephyr board, which is
  ``DXRT_TARGET`` unless ``soc.yaml`` overrides the qualifiers, the
  framework and package roots are merged into ``ZEPHYR_EXTRA_MODULES``, and
  ``find_package(Zephyr)`` runs. These are defaults: values the application set
  are kept.
* Other platforms: an explicit ``CMAKE_TOOLCHAIN_FILE`` wins,
  unless it is a framework toolchain file of another variant than the target
  needs, which stops configuration. Without one, the toolchain variant in
  ``soc.yaml`` selects ``cmake/toolchains/<variant>/toolchain.cmake``, and
  configure stops if the variant ships no such file. The full rules are in
  :ref:`toolchains-selection`.
* Zephyr with a vendor toolchain: the variant
  ``soc.yaml`` declares is handed to Zephyr unless the application set one. See
  :ref:`toolchains-selection`.

The framework's targets are created at the end of ``project()``, so link
against ``dxrt::<module>`` after it. Calling ``find_package`` again is a
no-op, as is the call made by the packages and modules the framework loads. A
later call may request further components, which load with the rest.
Changing the frozen build inputs afterwards is an error; see
:ref:`target-resolution-frozen-inputs`. A first call after
``project()`` cannot select compilers: it accepts an
application-configured toolchain for ``posix``, ``noos`` or ``bm``, or
Zephyr already loaded for a matching ``BOARD``.
Non-Zephyr builds check that the compiler matches the target; the rules,
including the compiler-name check for some variants, are in the Compiler Check
section of :ref:`reference-toolchains`. Custom cross toolchains own their
target ABI, sysroot and SDK setup. If ``project()`` is never called,
configuration fails with a diagnostic.

Target Naming
-------------

Nodes are registered via ``register_module()`` and exposed as
``<namespace>::<name>``. The namespace defaults to ``dxrt``; packages pass
``NAMESPACE`` so their modules are not mistaken for framework modules. The
framework modules are exposed under ``dxrt::``:

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Location
     - CMake Target
   * - ``lib/modules/gain_node.cpp``
     - ``dxrt::gain``
   * - ``lib/modules/biquad_node.cpp``
     - ``dxrt::biquad``
   * - ``lib/modules/iio/iio_source_node.cpp``
     - ``dxrt::iio_source``

``dxrt_list_modules()`` logs the modules registered so far and, when
compatibility rules skipped any, each skipped module with its reason.

Related
-------

* :doc:`../explanation/build-system`: why the lifecycle is ordered this
  way and how modules are registered.
* :doc:`../explanation/target-resolution`: why the resolution inputs are
  frozen.
* :doc:`target-descriptors/target-resolution`: the lookup and build-input rules.
* :doc:`environment-variables`: the environment forms of the inputs.
* :ref:`reference-toolchains`: toolchain variants and their selection.
