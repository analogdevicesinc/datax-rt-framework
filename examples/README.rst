.. doc-type: landing

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Examples and Demos
==================

.. description::

   Guided tutorials built around runnable DataX-RT examples, from host
   pipelines and custom nodes to package integration and hardware demos.

These are guided tutorials built around runnable examples, for developers who
learn by building: each takes you along one path to a visible result.
Most tutorials live beside their example or starter package. From an activated
workspace, their normal path is one command:

.. shell::

   $make -C "$DATAX_RT_FRAMEWORK_WORKSPACE" <example>

Advanced sections explain direct CMake, presets, individual targets, and
outside-workspace copies. Start with a host tutorial if you have no hardware;
follow the `Quick Start`_ first if you need a workspace. Task recipes are in
the `User Guides`_, and lookup material is in the reference section.

Shell commands use ``$DATAX_RT_FRAMEWORK_ROOT``, the framework checkout of an
activated workspace.

Keep one source project, generator, and configuration per CMake binary
directory. The workspace Make targets and advanced presets use the same
directory for a given example; neither uses a separate ``build/make`` tree. If
you intentionally switch cached inputs, clean or recreate that directory (or
use CMake's ``--fresh`` option) before configuring it again. See the
`CMake build directory rule`_ for commands and trade-offs.

Run on a Host
-------------

* `Host POSIX pipeline`_: build and run a finite, simulated multi-host
  pipeline.
* `Build Your First Custom Node`_: implement a moving-average node, connect
  a host signal chain, and check its samples and tests.
* `Conv1D external node`_: compare generated convolution output with a stored
  reference.

Package Integration
-------------------

* `Build Your First External Package`_: copy a starter package, then build and
  run its example with CMake.
* `Add Your First Target`_: describe a throwaway SoC in a package, build a
  host application for it, and meet the errors a target author sees.

Connect Hardware
----------------

* `No-OS demo`_: build and flash an ADC pipeline on MAX32690 without an OS.
* `IIO demo`_: inspect running Zephyr pipeline chains through an IIO server on
  MAX32690.

Run Across E8 Cores
-------------------

* `E8 M55 chain`_: run a sine-wave pipeline across the E8 HE and HP cores.
* `E8 Linux chain`_: run a pipeline across the E8 M55 cores, Linux on APSS, and
  a PC host.

.. source-link-targets

.. _Host POSIX pipeline: host_posix/README.rst
.. _Build Your First Custom Node: custom_node/README.rst
.. _Quick Start: ../doc/examples/quick-start.rst
.. _User Guides: ../doc/user-guide/index.rst
.. _Conv1D external node: conv1d_node/README.rst
.. _Build Your First External Package: external_package/README.rst
.. _Add Your First Target: ../doc/examples/first-target.rst
.. _No-OS demo: no_os_demo/README.rst
.. _IIO demo: iio_demo/README.rst
.. _E8 M55 chain: e8_m55_chain/README.rst
.. _E8 Linux chain: e8_linux_chain/README.rst
.. _CMake build directory rule: ../doc/reference/cmake-integration.rst#cmake-build-directories
