.. doc-type: how-to; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _framework-add-target:

.. _package-add-target:

Add a Target
============

.. description::

   Add a SoC target to the framework tree or to a package: write soc.yaml,
   add board files and a flash hook, and configure a build for it.

This guide is for framework contributors who add hardware under
:file:`lib/target/`, and for package developers who add hardware to an
existing :term:`package`. At the end, ``DXRT_TARGET=acme_evk/acme100/m0``
configures a build. For a package target, the framework selects the package
for it. Steps that differ between the routes use the tabs "Framework
target", "Package target" and "Standalone folder".

The steps use the :term:`SoC` ``acme100`` of the :term:`family` ``acme`` on
the :term:`board` ``acme_evk``, with the :term:`subsystem` ``m0``. A package
target uses the package ``acme``. Steps marked "(Zephyr)" apply only when the
target builds with Zephyr.

For the target model and the choice between framework and package targets,
see :ref:`about-targets`. For descriptor lookup and build selection, see
:ref:`target-resolution`.

Choose Where the Target Lives
-----------------------------

The "Package target" tab covers both a package in
:file:`<framework>/packages` and an external package on
:envvar:`DATAX_RT_PACKAGE_PATH`; the steps that differ say so. Which tool
reads which variable is in :ref:`package-discovery-readers`.

.. list-table::
   :header-rows: 1
   :widths: 25 75

   * - Place
     - What it needs
   * - In the framework tree
     - Use :file:`lib/target/<vendor>/<soc>/`, for example
       :file:`lib/target/maxim/max78000/`. No variable is needed.
   * - In a package inside the framework
     - Use :file:`<framework>/packages/<pkg>/targets/<family>/<soc>/`. A
       package with only :file:`targets/` is valid and needs no manifest.
       The build selects the package because it provides the target. No
       variable is needed.
   * - In an external package
     - Use :file:`<pkg>/targets/...`. Set
       :envvar:`DATAX_RT_PACKAGE_PATH` to the package root, not its parent,
       and :envvar:`DXRT_EXTRA_TARGETS` to :file:`<pkg>/targets` for the
       Codegen CLI.
   * - In a standalone folder
     - Put :file:`<dir>/<family>/<soc>/soc.yaml` or
       :file:`<dir>/<soc>/soc.yaml` in a folder, and add
       :file:`<dir>/dxrt-package.yaml` with a ``layout`` block that holds
       ``targets: .``. Set :envvar:`DATAX_RT_PACKAGE_PATH` and
       :envvar:`DXRT_EXTRA_TARGETS` to :file:`<dir>`. The package id
       defaults to the directory name.

:envvar:`DXRT_EXTRA_TARGETS` alone serves only the Codegen CLI: the build
ignores it and warns ``DXRT_EXTRA_TARGETS (...) is no longer read``, and
configure then fails with ``No soc directory named ...``. Also,
``chain validate`` prints OK when it does not find the target; it only skips
the check, so it does not prove discovery.

Prerequisites
-------------

* A framework checkout you can build, with :envvar:`DATAX_RT_FRAMEWORK_ROOT`
  pointing to it; see :ref:`framework-development`.
* A :term:`toolchain variant` for the SoC: ``zephyr`` for a Zephyr board, or a
  variant in :file:`cmake/toolchains/` that ships a :file:`toolchain.cmake`
  (framework route); see :ref:`toolchains-variants`. The variant must already
  exist; a package cannot add one.
* (Package route) An existing package; see :ref:`package-create` and
  :ref:`package-layout`.
* (Zephyr) A board that Zephyr already knows, and a Zephyr environment such as
  an activated workspace. The framework adds no Zephyr board root.
* An application to configure. Its :file:`CMakeLists.txt` calls
  ``find_package(DataxRtFramework 0.4 CONFIG REQUIRED)`` before
  ``project()``. A Zephyr application also needs a :file:`prj.conf`.

Files This Guide Creates
------------------------

.. tab-set::

   .. tab-item:: Framework target

      .. code-block:: text
         :caption: Files under lib/target/ (optional files marked)

         lib/target/acme/
         ├── compatibility.yaml            # optional
         └── acme100/
             ├── soc.yaml
             ├── CMakeLists.txt            # optional
             └── acme_evk/
                 ├── board.yaml
                 ├── CMakeLists.txt        # optional
                 ├── acme_evk_acme100_m0.conf
                 └── acme_evk_acme100_m0.overlay

   .. tab-item:: Package target

      .. code-block:: text
         :caption: Files in the package (optional files marked)

         acme/targets/
         └── acme100/
             ├── soc.yaml
             ├── compatibility.yaml        # optional
             ├── CMakeLists.txt            # optional
             └── acme_evk/
                 ├── board.yaml
                 ├── CMakeLists.txt        # optional
                 ├── acme_evk_acme100_m0.conf
                 └── acme_evk_acme100_m0.overlay

      The tree shows the SoC directly under :file:`targets/`; step 1 shows
      the other placement.

   .. tab-item:: Standalone folder

      .. code-block:: text
         :caption: Files in the folder (optional files marked)

         acme/
         ├── dxrt-package.yaml
         ├── compatibility.yaml            # optional family rules
         └── acme100/
             ├── soc.yaml
             ├── compatibility.yaml        # optional override
             └── acme_evk/
                 ├── board.yaml
                 ├── acme_evk_acme100_m0.conf
                 └── acme_evk_acme100_m0.overlay

      :file:`dxrt-package.yaml` holds a ``layout`` block with ``targets: .``:

      .. code-block:: yaml

         layout:
           targets: .

Steps
-----

#. Create the SoC directory. The directory name is the SoC name. The SoC name
   must be unique across the framework and every discovered package, selected
   or not; see :ref:`soc-yaml-soc-directory`.

   .. warning::

      With a duplicate SoC name the build stops with ``SoC 'acme100' is
      provided by multiple directories``.

   .. tab-set::

      .. tab-item:: Framework target

         Create :file:`lib/target/acme/acme100/`. The directory above it,
         ``acme``, is the family name.

      .. tab-item:: Package target

         This tab covers a package in :file:`<framework>/packages` and an
         external package alike. Create the SoC directory under the
         package's target root, which is :file:`targets/` by default.

         * With a family directory: create :file:`acme/targets/acme/acme100/`.
           Set the ``family`` value in :file:`soc.yaml` to the name of the
           directory above the SoC directory, here ``acme``.
         * Directly under :file:`targets/`: create
           :file:`acme/targets/acme100/`. No family directory exists, so a
           :file:`compatibility.yaml` in :file:`targets/` acts as the family
           file.

         A package SoC reads only its own family file; see
         :ref:`about-targets-compatibility`.

      .. tab-item:: Standalone folder

         Create the SoC directory in the folder, either
         :file:`acme/acme100/` or :file:`acme/<family>/acme100/`. When the
         SoC sits directly under the folder, :file:`acme/compatibility.yaml`
         is the family file. Toolchains must already exist in
         :file:`cmake/toolchains/`; a folder cannot add one.

#. Write :file:`soc.yaml` in the SoC directory. The keys are in
   :ref:`soc-yaml`. Add ``links`` only for a target that takes part in
   multi-target chains.

   For Zephyr, use the ``zephyr`` toolchain entry. ``soc.yaml`` does not
   name the board: the build takes ``BOARD`` from the target, here
   ``acme_evk/acme100/m0``; see :ref:`soc-yaml`.

   .. code-block:: yaml
      :caption: soc.yaml (Zephyr)

      family: acme
      subsystems:
        acme100/m0:
          arch: arm
          toolchain:
            zephyr: zephyr

   For another platform, name a variant; ``acme-sdk`` stands for yours.
   For the ``env`` inputs, see :ref:`toolchains-inputs`.

   .. code-block:: yaml
      :caption: soc.yaml (other platform)

      family: acme
      subsystems:
        acme100/m0:
          arch: arm
          toolchain:
            bm: acme-sdk

   If no variant fits, see :ref:`add-a-toolchain-variant`; for why a variant
   lives in the framework, see :ref:`about-targets-toolchains`. On the
   package route, pass the toolchain file at configure time, as in
   :ref:`Verify <package-add-target-verify>`.

#. Create the board directory ``acme_evk/`` in the SoC directory. Its name is
   the board segment of the target identifier. Add a :file:`board.yaml` that
   lists the subsystems of :file:`soc.yaml` the board supports; see
   :ref:`target-directory-board-descriptor`.

   .. code-block:: yaml
      :caption: acme_evk/board.yaml

      subsystems: [m0]

#. (Zephyr) Add board files to the board directory. Name them after the
   target with ``/`` replaced by ``_``. Only code generation reads them; the
   CMake build does not. See :ref:`target-directory-board-files`. A package
   target that needs Kconfig symbols is covered in
   :ref:`target-directory-kconfig`.

#. Optional: add :file:`compatibility.yaml` to exclude or restrict modules
   for the SoC or its family; see :ref:`compatibility-yaml` and
   :ref:`manage-module-compatibility`.

#. Optional: define the flash hook ``dxrt_flash`` in a :file:`CMakeLists.txt`
   in the board directory; the framework adds it after the SoC directory.
   Replace ``acme-flash`` with your flash tool; the rules are in
   :ref:`target-directory-cmake` and :ref:`target-directory-flash-hooks`.

   .. code-block:: cmake
      :caption: CMakeLists.txt in the board directory (acme100/acme_evk/)

      # zephyr/zephyr.hex is the Zephyr output; other platforms use their
      # own image path.
      add_custom_target(flash_acme
          COMMAND acme-flash "${CMAKE_BINARY_DIR}/zephyr/zephyr.hex"
          COMMENT "Flashing ${DXRT_TARGET}"
          VERBATIM
      )
      # The posix platform already defines dxrt_flash as a no-op.
      if(NOT TARGET dxrt_flash)
          add_custom_target(dxrt_flash DEPENDS flash_acme)
      endif()

   .. warning::

      Building ``dxrt_flash`` or ``flash_acme`` writes to the connected
      hardware. Build either one only when you intend to flash.

#. (Zephyr) Add :file:`test_support.cmake`:

   .. tab-set::

      .. tab-item:: Framework target

         Add :file:`lib/target/acme/acme100/test_support.cmake` next to
         :file:`soc.yaml`; see :ref:`testing-target-support`.
         A framework pull request needs a test that demonstrates the target.

      .. tab-item:: Package target

         Optional: add :file:`acme/targets/acme100/test_support.cmake` to run
         the framework tests on the target; see
         :ref:`package-test`.

#. Make the target discoverable:

   .. tab-set::

      .. tab-item:: Framework target

         Nothing to add. The build and the Codegen CLI read :file:`lib/target/`
         directly.

      .. tab-item:: Package target

         For a package in :file:`<framework>/packages`, nothing is needed.
         For an external package, add its root to
         :envvar:`DATAX_RT_PACKAGE_PATH` and its :file:`targets/` directory
         to :envvar:`DXRT_EXTRA_TARGETS`; see
         :ref:`package-discovery-readers`:

         .. shell::

            $export DATAX_RT_PACKAGE_PATH=/path/to/acme
            $export DXRT_EXTRA_TARGETS=/path/to/acme/targets

      .. tab-item:: Standalone folder

         Set both variables, as in the table at the top:

         .. shell::

            $export DATAX_RT_PACKAGE_PATH=/path/to/acme
            $export DXRT_EXTRA_TARGETS=/path/to/acme

.. _package-add-target-verify:

Verify
------

#. Configure the application for the target:

   .. shell::

      $cmake -S path/to/app -B build \
          -DDXRT_TARGET=acme_evk/acme100/m0 -DDXRT_PLATFORM=zephyr

   For another platform, set ``DXRT_PLATFORM`` to its name. On the package
   route with a placeholder variant such as ``acme-sdk``, also pass
   ``-DCMAKE_TOOLCHAIN_FILE=/path/to/acme-sdk.cmake``.

   The configure ends with ``Configuring done`` and ``Generating done``, and
   the log shows ``[DXRT] Target:  acme_evk/acme100/m0``. For full checks
   and failures, see :ref:`verify-soc-target`.

#. If you added the flash hook, look for your flash target in the list of
   build targets:

   .. shell::

      $cmake --build build --target help

   The list contains ``flash_acme``. On the ``posix`` platform the list always
   contains ``dxrt_flash``, so look for ``flash_acme`` there too.

Next Steps
----------

* :ref:`verify-soc-target`: confirm that the target resolves and fix common
  failures.
* :ref:`testing-target-support`: the test hooks of a target.
* :ref:`package-add-example`: build an example for the target with a
  preset (package target).
* :ref:`package-test`: tests that run on the target (package target).
* :ref:`tutorial-first-target`: a walkthrough of a target on the host without
  hardware.
* :ref:`reference-target-descriptors`: the keys and files of a target.
* :ref:`about-targets`: the target model and the four placements.
