.. doc-type: tutorial; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _tutorial-first-target:

Add Your First Target
=====================

.. description::

   Create a throwaway package with one SoC target, configure an example
   against it, and meet two common errors.

This tutorial is for developers who have never added a :term:`target`. You
create a throwaway :term:`package` that holds one :term:`SoC` with a host
subsystem, and you select it as ``DXRT_TARGET=acme_evk/acme100/cpu``. At
the end, an existing example application configures, builds, and runs
against your target. No hardware, SDK, or Zephyr is required.

Before You Begin
----------------

* Activate a workspace that contains the framework checkout (see
  :ref:`cim-activate-workspace`). The commands use the
  :envvar:`DATAX_RT_FRAMEWORK_ROOT` that the activation sets. Activation
  also puts the framework on the CMake package search path, so the ``cmake``
  commands below pass no ``CMAKE_PREFIX_PATH``.
* Use CMake 3.31 or later, a C++20 compiler, and a Linux host.

Use a fresh ``~/first-target-tutorial`` directory for your work. Run all
commands in one shell, because later steps use variables set in earlier ones.

Create the Package
------------------

#. **Check the framework location.**

   .. shell::

      $echo "$DATAX_RT_FRAMEWORK_ROOT"

   You see the path of your framework checkout, for example:

   .. code-block:: text

      /home/user/dsdk-datax-rt-framework/datax-rt-framework

#. **Create the package directories.**

   The package is named ``acme``. Its ``targets/`` directory holds the
   ``acme`` family, and the family holds the ``acme100`` SoC:

   .. shell::

      $mkdir -p ~/first-target-tutorial/acme/targets/acme/acme100
      $cd ~/first-target-tutorial
      $find acme | sort

   You see:

   .. code-block:: text

      acme
      acme/targets
      acme/targets/acme
      acme/targets/acme/acme100

#. **Create the SoC descriptor.**

   The file ``soc.yaml`` names the family and one subsystem, ``cpu``, that
   builds with the ``gcc`` toolchain variant on the ``posix`` platform.
   Create it in your editor with this content:

   .. code-block:: yaml
      :caption: acme/targets/acme/acme100/soc.yaml

      family: acme

      subsystems:
        cpu:
          arch: x86_64
          toolchain:
            posix:
              variant: gcc
              triplet: x86_64-linux-gnu

#. **Set the architecture of your machine.**

   .. shell::

      $sed -i "s/x86_64/$(uname -m)/g" acme/targets/acme/acme100/soc.yaml

#. **Print the file.**

   .. shell::

      $cat acme/targets/acme/acme100/soc.yaml

   The ``arch`` and ``triplet`` lines now show the architecture of your
   machine (``x86_64`` on most PCs). The other lines are as shown above.

#. **Make the package discoverable.**

   The framework looks for packages in the directories listed in
   :envvar:`DATAX_RT_PACKAGE_PATH`. Set it:

   .. shell::

      $export DATAX_RT_PACKAGE_PATH=~/first-target-tutorial/acme
      $echo "$DATAX_RT_PACKAGE_PATH"

   You see:

   .. code-block:: text

      /home/user/first-target-tutorial/acme

Configure an Application
------------------------

#. **Store the path of the example application.**

   You configure the ``host_posix`` example later. A variable shortens the
   commands:

   .. shell::

      $export APP="$DATAX_RT_FRAMEWORK_ROOT/examples/host_posix"
      $echo "$APP"

   You see the path of the example, for example:

   .. code-block:: text

      /home/user/dsdk-datax-rt-framework/datax-rt-framework/examples/host_posix

#. **Configure the example against the target.**

   .. shell::

      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/cpu

   The target identifier has the form ``board/soc/subsystem``. The framework
   finds the ``acme100`` directory in your package and reads its
   ``soc.yaml``, but the configure fails. Near the end of the error you see
   (paths shortened, lines wrapped here):

   .. code-block:: text

      [dxrt-resolve-build] Board 'acme_evk' is not declared under
      ~/first-target-tutorial/acme/targets/acme/acme100;
      available boards: none

#. **Add the board directory.**

   The first segment of the target identifier, ``acme_evk``, names a
   directory inside the SoC directory. That directory is a board only if it
   holds a ``board.yaml``, which lists the subsystems the board supports.
   Create both:

   .. shell::

      $mkdir acme/targets/acme/acme100/acme_evk
      $echo "subsystems: [cpu]" > acme/targets/acme/acme100/acme_evk/board.yaml

#. **Configure again.**

   .. shell::

      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/cpu

   The configure succeeds. Lines of the output show what the framework
   resolved:

   .. code-block:: text

      -- [DXRT] Target:  acme_evk/acme100/cpu
      -- [DXRT] SoC dir: ~/first-target-tutorial/acme/targets/acme/acme100
      -- [DXRT] Toolchain file:
         <framework>/cmake/toolchains/gcc/toolchain.cmake (soc.yaml: gcc)
      ...
      -- Build files have been written to: ~/first-target-tutorial/build

#. **Build and run the application.**

   .. shell::

      $cmake --build build --parallel
      $./build/app

   The build ends with ``Built target`` lines, and the application ends
   with:

   .. code-block:: text

      === All chain switching complete, shutting down ===
      Done!

Break the Target on Purpose
---------------------------

You make two common mistakes, read each message, and repair them.

#. **Name a subsystem that the SoC does not have.**

   Configure with ``m0`` instead of ``cpu``:

   .. shell::

      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/m0

   The configure fails. Near the end of the error you see:

   .. code-block:: text

      no subsystem matching 'm0' found in 'subsystems'

   The ``soc.yaml`` of ``acme100`` defines only ``cpu``. The other lines of
   the error are warnings about unrelated descriptors and do not matter here.

#. **Repair the target.**

   .. shell::

      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/cpu

   The configure ends with ``Build files have been written to`` again.

#. **Provide the same SoC twice.**

   Copy the SoC directory to a second place in your package:

   .. shell::

      $cp -r acme/targets/acme/acme100 acme/targets/acme100
      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/cpu

   The configure fails. The framework identifies a SoC by its directory name
   alone, so two directories named ``acme100`` are ambiguous. You see (paths
   shortened and the lines wrapped here):

   .. code-block:: text

      SoC 'acme100' is provided by multiple directories:
      ~/first-target-tutorial/acme/targets/acme100,
      ~/first-target-tutorial/acme/targets/acme/acme100

#. **Remove the copy.**

   .. shell::

      $rm -r acme/targets/acme100
      $cmake -S "$APP" -B build -DDXRT_TARGET=acme_evk/acme100/cpu

   The configure succeeds again.

What You Built
--------------

You created a package outside the framework tree, described one SoC with
a posix subsystem, made the package discoverable, and selected it with a
target identifier. You declared its board in a ``board.yaml``, configured,
built, and ran the ``host_posix`` example on it, and you read the errors you
meet when you add a target. This is the
final layout:

.. code-block:: text

   first-target-tutorial
   |-- build/
   `-- acme/
       `-- targets/
           `-- acme/
               `-- acme100/
                   |-- acme_evk/
                   |   `-- board.yaml
                   `-- soc.yaml

You can delete ``~/first-target-tutorial`` when you are done. Nothing outside
it changed.

Next Steps
----------

* Add a target for real hardware: :ref:`how-to-targets`.
* Look up every ``soc.yaml`` key: :ref:`soc-yaml`.
* See which files a SoC and a board directory can hold:
  :ref:`target-directory`.
* Understand what a target is and where it should live: :ref:`about-targets`.
