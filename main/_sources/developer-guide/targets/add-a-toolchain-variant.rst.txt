.. doc-type: how-to; audience: contributor, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _add-a-toolchain-variant:

Add a Toolchain Variant
=======================

.. description::

   Add a toolchain variant to the framework so that a target can select it
   by name, and check it with a configure.

This guide shows contributors how to add a :term:`toolchain variant` to the
framework. Use it when a SoC needs a compiler setup that no shipped variant
provides. The examples use the variant ``acme-sdk``, which needs the input
``ACME_SDK_DIR``, and the target ``acme_evk/acme100/m0``.

A variant lives only in the framework. A package cannot add one; see
:ref:`about-targets-toolchains`. The rules for a variant are in
:ref:`toolchains-adding-a-variant`.

Prerequisites
-------------

* A framework checkout you can build, with :envvar:`DATAX_RT_FRAMEWORK_ROOT`
  pointing to it.
* A target whose :file:`soc.yaml` exists; see :ref:`framework-add-target`.
* The cross-compiler and the SDK installed on your machine.

Steps
-----

#. Create :file:`cmake/toolchains/acme-sdk/toolchain.cmake`. Model it on
   :file:`cmake/toolchains/maxim-sdk/toolchain.cmake`. A
   skeleton for a bare-metal Arm compiler:

   .. code-block:: cmake
      :caption: cmake/toolchains/acme-sdk/toolchain.cmake

      # Copyright (c) 2026 Analog Devices, Inc.
      # SPDX-License-Identifier: BSD-3-Clause

      # The framework has resolved ACME_SDK_DIR before project().
      if(NOT ACME_SDK_DIR AND DEFINED ENV{ACME_SDK_DIR})
          set(ACME_SDK_DIR "$ENV{ACME_SDK_DIR}")
      endif()

      # The file also runs for every try_compile().
      list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ACME_SDK_DIR)
      list(REMOVE_DUPLICATES CMAKE_TRY_COMPILE_PLATFORM_VARIABLES)

      set(CMAKE_SYSTEM_NAME Generic)
      set(CMAKE_SYSTEM_PROCESSOR arm)
      set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

      find_program(CMAKE_C_COMPILER arm-none-eabi-gcc
          HINTS "${ACME_SDK_DIR}/bin" REQUIRED)
      find_program(CMAKE_CXX_COMPILER arm-none-eabi-g++
          HINTS "${ACME_SDK_DIR}/bin" REQUIRED)

   The file must also work when ``try_compile`` loads it again, which is why
   it lists the variables in ``CMAKE_TRY_COMPILE_PLATFORM_VARIABLES``. The
   ``maxim-sdk`` file does the same.

#. Declare the inputs in the ``soc.yaml`` of the target, under the
   ``toolchain`` entry of the platform. The ``env`` list names each input
   the framework must require:

   .. code-block:: yaml
      :caption: soc.yaml

      subsystems:
        acme100/m0:
          arch: arm
          toolchain:
            bm:
              variant: acme-sdk
              env: [ACME_SDK_DIR]

   The file name is the registration. Nothing else lists the variant.

#. (Optional) Add a compiler check. Without one, the framework logs that no
   check exists. A check is a change to the framework toolchain module, not
   to the variant directory; see :ref:`toolchains-adding-a-variant`.

#. Configure, and pass the input with ``-D``:

   .. shell::

      $cmake -S . -B build -DDXRT_TARGET=acme_evk/acme100/m0 \
          -DDXRT_PLATFORM=bm -DACME_SDK_DIR=/opt/acme-sdk

   The log names the toolchain file and the variant. If ``ACME_SDK_DIR`` is
   missing, the configure stops and the message names it.

#. Check the environment route. Export the input and configure a fresh build
   directory without ``-DACME_SDK_DIR``:

   .. shell::

      $export ACME_SDK_DIR=/opt/acme-sdk
      $cmake -S . -B build-env -DDXRT_TARGET=acme_evk/acme100/m0 \
          -DDXRT_PLATFORM=bm

   Do not reuse ``build``: the first configure cached ``ACME_SDK_DIR`` there,
   and a cache entry outranks the environment; :ref:`toolchains-precedence`
   lists the order.

Related
-------

* :ref:`toolchains-adding-a-variant`: the rules for a variant.
* :ref:`toolchains-inputs`: how the framework requires inputs.
* :ref:`about-targets-toolchains`: why toolchains belong to the framework.
* :ref:`verify-soc-target`: check that the target resolves.
