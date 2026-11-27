.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Run a Signal Chain Across E8 M55 Cores
======================================

.. description::

   Build and flash a sine-wave pipeline across the two Cortex-M55 cores of an
   Alif Ensemble E8 DevKit and read its peak output from the HP console.

.. role:: he-color
   :class: host-color-swatch controller-color

.. role:: hp-color
   :class: host-color-swatch worker1-color

In this tutorial, you will build and flash a signal chain that runs across the
two Cortex-M55 cores on an Alif Ensemble E8 DevKit. The HE core generates a
sine wave; the HP core applies a gain and consumes the samples. When the chain
is running, the HP console reports the peak of each thousand processed blocks.

.. mermaid::

   flowchart LR
       sine["Sine wave<br/>RTSS-HE"] --> gain["Gain: 0.5<br/>RTSS-HP"]
       gain --> sink["Log sink<br/>RTSS-HP"]
       classDef he_host fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef hp_host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       class sine he_host
       class gain,sink hp_host
       linkStyle default stroke:#64748b,stroke-width:2px

.. list-table:: Legend
   :class: host-color-legend
   :header-rows: 1
   :widths: 75 25
   :align: center
   :width: 50%

   * - Role
     - Color
   * - RTSS-HE core
     - :he-color:`■`
   * - RTSS-HP core
     - :hp-color:`■`

Before You Begin
----------------

* An activated `Development Workspace`_ with the E8 DevKit target integration
  and Zephyr SDK installed.
* An Alif Ensemble E8 DevKit connected to the host, with its J-Link tools
  available in the workspace.

The firmware runs continuously on the board. A host-side Ctrl+C does not stop
it; use the board reset or power control when you are finished.

Build, Flash, and Observe
-------------------------

Follow the numbered sequence to build, flash, and observe the two-core chain:

#. **Build both core images.**

   Enter the example directory in the framework checkout and build one image
   per M55 core:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/e8_m55_chain"
      $cmake -S . -B build/he -DDXRT_TARGET=ensemble_e8_dk/ae822fa0e5597ls0/rtss_he
      $cmake --build build/he
      $cmake -S . -B build/hp -DDXRT_TARGET=ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp
      $cmake --build build/hp

   Both images are needed: the HE produces the signal and the HP manages the
   pipeline and consumes it. A successful build does not yet verify the
   shared-memory link or the running pipeline.

   If configuration stops with ``undefined node label 'uart4_default'``, the
   workspace's Zephyr checkout is older than the version the framework pins.
   Update it with ``make -C "$WORKSPACE" install-sdk-deps``; see `Workspace
   Commands`_.

#. **Flash both images together.**

   The E8 boots every core from one package, so flash the HE and HP images in
   a single operation:

   .. shell::

      $board="$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk"
      $"$board/scripts/flash.sh" --he build/he/zephyr/zephyr.bin \
        --hp build/hp/zephyr/zephyr.bin

   .. note::

      Each build also provides a ``dxrt_flash`` target, but it flashes only
      that build's core and leaves the other core on a stub image. Use
      ``flash.sh`` with both images for this example.

   If more than one J-Link is attached, set ``ALIF_JLINK_SN`` to the DevKit
   probe's serial number; the script lists the serial numbers it finds.

#. **Observe the pipeline.**

   Stream the HP console over RTT:

   .. shell::

      $"$board/scripts/rtt-view.sh" build/hp

   You see:

   .. code-block:: text

      1000 blocks, peak 0.400000

   The HP console reports this line periodically. The exact log prefix and
   floating-point formatting can vary. The important
   result is that the HP sink continues receiving blocks and reports a peak
   near ``0.4``: the configured sine amplitude is ``0.8`` and the HP gain is
   ``0.5``. This runtime check requires the physical DevKit; a successful
   build alone cannot establish that the cores communicated.

   .. tip::

      Pass ``build/he`` to ``rtt-view.sh`` to read the HE console instead.
      Press ``Ctrl+C`` to close the viewer; the firmware keeps running.

What You Built
--------------

You built one image per M55 core, flashed both in a single operation, and read
the HP sink's peak value over RTT. A peak near ``0.4`` shows that samples
generated on the HE core crossed the shared-memory link to the HP core.

Code Walkthrough
----------------

The pipeline definition in |host_config.hpp| assigns the sine-wave source to
``HostHe`` and the gain and sink to ``HostHp``. The same definition is
available to both firmware images:

.. code-block:: cpp

   {.id = NodeSineWave,
    .host = HostHe,
    .parameters = {
        {.name = "frequency", .value = "250"},
        {.name = "amplitude", .value = "0.8"},
        {.name = "sample_rate", .value = "8000"},
        {.name = "num_samples", .value = "256"},
    }},
   {.id = NodeGain,
    .host = HostHp,
    .parameters = {{.name = "scale_linear", .value = "0.5"}}},
   {.id = NodeSink, .host = HostHp},

|main_rtss_he.cpp| registers ``SineWaveNode`` and runs the HE host.
|main_rtss_hp.cpp| creates the pipeline manager, registers the gain and log
sink, and services the chain. The ``make_link()`` helper in
|host_config.hpp| points both cores at opposite sides of the shared-memory
rings.

``DXRT_TARGET`` selects the core; |CMakeLists.txt| uses it to add that core's
entry point and node modules. See `Pipeline Architecture`_ for the
manager/host model.

Next Steps
----------

* `E8 Linux chain`_ is the next tutorial: it extends the pipeline to Linux on
  the APSS and a PC host.
* `Control a Pipeline from the Zephyr Shell`_ adds console commands to the
  parent host that owns the pipeline manager, here the HP core.
* `Pipeline Runtime`_ lists the runtime states, executors, and message links.
* `Pipeline Architecture`_ and `Signal Chain Concepts`_ explain the manager and
  host model and the node and buffer concepts used by the source and sink.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them.

.. source-link-targets

.. _Development Workspace: ../../targets/datax-rt-framework/README.rst
.. _Workspace Commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _E8 Linux chain: ../e8_linux_chain/README.rst
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _Signal Chain Concepts: ../../doc/explanation/signal-chain.rst
.. _Control a Pipeline from the Zephyr Shell: ../../doc/user-guide/pipeline-shell.rst
.. _Pipeline Runtime: ../../doc/reference/pipeline-runtime.rst

.. |host_config.hpp| replace:: `host_config.hpp <src/host_config.hpp>`__
.. |main_rtss_he.cpp| replace:: `main_rtss_he.cpp <src/main_rtss_he.cpp>`__
.. |main_rtss_hp.cpp| replace:: `main_rtss_hp.cpp <src/main_rtss_hp.cpp>`__
.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |CMakePresets.json| replace:: `CMakePresets.json <CMakePresets.json>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
