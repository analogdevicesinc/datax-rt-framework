.. doc-type: explanation; audience: integrator, contributor

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

.. _about-targets-toolchains:

About Toolchains
================

.. description::

   A target does not ship a compiler. It names the toolchain it needs, and the
   framework configures that toolchain from the target.

A target does not ship a compiler. It names the toolchain it needs, and the
framework configures that toolchain from the target. An application therefore
stays minimal: it calls ``find_package`` and then ``project()``, and it sets
no compiler, sysroot or toolchain file.

The chain runs once per configure:

.. mermaid::

   flowchart LR
      Yaml["soc.yaml<br/>toolchain: variant, env"]
      Target["DXRT_TARGET<br/>resolves the variant"]
      File["cmake/toolchains/<br/>variant/toolchain.cmake"]
      Inputs["Inputs from -D,<br/>cache or environment"]
      Check["project(), then<br/>the compiler check"]

      Yaml --> Target --> File --> Inputs --> Check

#. A ``soc.yaml`` declares, for each platform of a subsystem, a toolchain
   ``variant`` and the ``env`` inputs it needs, such as an SDK path. A
   cross-compiler ``triplet`` can go with it.
#. ``DXRT_TARGET`` resolves to one subsystem, and that entry gives the
   variant for the platform.
#. Before ``project()``, the framework sets
   ``cmake/toolchains/<variant>/toolchain.cmake`` as
   ``CMAKE_TOOLCHAIN_FILE``, unless you passed a file of your own.
#. The framework reads each required input from a ``-D`` option, the cache or
   the environment, and exports it to the environment. The toolchain file
   and the ``try_compile`` probes then see it. A missing input stops the
   configure with a message that names it.
#. After ``project()``, the framework checks that the compiler matches the
   target.

Toolchains belong to the framework. The framework looks for a variant only in
its own ``cmake/toolchains`` directory, so a package cannot add one. A package
target can declare a variant that the framework ships, or can supply a
toolchain file at configure time. The reason is control: one place owns
the compiler flags that every package build shares, and a package cannot
change them for the others.

Zephyr differs. The Zephyr build system finds the toolchain, so the framework
does not set a toolchain file. It passes the declared variant as
``ZEPHYR_TOOLCHAIN_VARIANT`` and the board from ``soc.yaml`` to Zephyr, and
keeps any value you set. It does not check the compiler.

For the precedence of each setting, see :ref:`toolchains-precedence`. For the
selection rules, the inputs and the compiler check, see
:ref:`reference-toolchains`. To add a variant, see
:ref:`add-a-toolchain-variant`.
