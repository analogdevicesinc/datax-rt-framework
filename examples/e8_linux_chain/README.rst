.. doc-type: tutorial; audience: app-developer, integrator

..
   Copyright (c) 2026 Analog Devices, Inc.
   SPDX-License-Identifier: BSD-3-Clause

Run a Linux-Backed Signal Chain Across the E8
=============================================

.. description::

   Build and flash a sine-wave pipeline across two Cortex-M55 cores, Linux on
   the APSS, and a PC host, and read the peak at the PC sink.

.. role:: he-color
   :class: host-color-swatch controller-color

.. role:: hp-color
   :class: host-color-swatch worker1-color

.. role:: apss-color
   :class: host-color-swatch worker2-color

.. role:: pc-color
   :class: host-color-swatch worker3-color

In this tutorial, you will build and run a signal chain that crosses four
hosts: the E8 RTSS-HE, RTSS-HP, Linux on the APSS, and a PC connected over the
DevKit's MCU USB port. The HE generates a sine wave, two gain nodes process
it, and the PC reports the peak received by the final sink.

This walkthrough flashes the DevKit, including its Linux boot images. Do not
run the flash step on a board whose current contents you need to preserve.

Before You Begin
----------------

* An activated `Development Workspace`_ with the Alif E8 DevKit integration,
  Zephyr SDK, J-Link, and Alif Security Toolkit installed.
* An Alif Ensemble E8 DevKit connected to the host.
* ``ALIF_APSS_SYSROOT`` pointing to the E8 Linux sysroot and
  ``ALIF_APSS_IMAGES`` pointing to Alif's ``prebuilt-images/DevKit``
  directory.
  Activation normally sets these workspace paths; see `Environment
  Variables`_.

The PC host uses the DevKit's USB serial gadget, and the HP manager exposes an
IIO server on UART4. The APSS image and sysroot are required for the Linux
build. The board and its
flash tools are required for the end-to-end run; host-side compilation does
not verify cross-core communication.

.. mermaid::

   flowchart LR
       sine["Sine wave<br/>RTSS-HE"] --> hp["Gain: 0.5<br/>RTSS-HP"]
       hp --> apss["Gain: 0.5<br/>Linux APSS"]
       apss --> sink["Log sink<br/>PC"]
       classDef he_host fill:#dbeafe,stroke:#2563eb,color:#172554,stroke-width:2px
       classDef hp_host fill:#d1fae5,stroke:#059669,color:#064e3b,stroke-width:2px
       classDef apss_host fill:#ffedd5,stroke:#ea580c,color:#7c2d12,stroke-width:2px
       classDef pc_host fill:#ede9fe,stroke:#7c3aed,color:#4c1d95,stroke-width:2px
       class sine he_host
       class hp hp_host
       class apss apss_host
       class sink pc_host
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
   * - Linux on the APSS
     - :apss-color:`■`
   * - PC host
     - :pc-color:`■`

Build, Flash, and Run
---------------------

Follow the numbered sequence to build, flash, and run all four hosts:

#. **Check the Alif image paths.**

   Confirm that the Linux sysroot and Alif's prebuilt images are available:

   .. shell::

      $test -d "$ALIF_APSS_SYSROOT"
      $test -d "$ALIF_APSS_IMAGES/BASE_IMAGES"
      $test -d "$ALIF_APSS_IMAGES/TINY_IMAGES"

   Each command should complete without an error.

#. **Build all four hosts.**

   Enter the example directory in the framework checkout. Configure and build
   the HE and HP firmware, the Linux APSS application, and the PC host:

   .. shell::

      $cd "$DATAX_RT_FRAMEWORK_ROOT/examples/e8_linux_chain"
      $soc=ensemble_e8_dk/ae822fa0e5597ls0
      $cmake -S . -B build/he -DDXRT_PLATFORM=zephyr -DDXRT_TARGET=$soc/rtss_he
      $cmake --build build/he
      $cmake -S . -B build/hp -DDXRT_PLATFORM=zephyr -DDXRT_TARGET=$soc/rtss_hp
      $cmake --build build/hp
      $cmake -S . -B build/apss -DDXRT_PLATFORM=posix -DDXRT_TARGET=$soc/apss \
        -DCMAKE_BUILD_TYPE=MinSizeRel
      $cmake --build build/apss
      $cmake -S . -B build/pc -DDXRT_PLATFORM=posix -DDXRT_TARGET=host
      $cmake --build build/pc

   If the HE or HP configuration stops with ``undefined node label
   'uart4_default'``, the workspace's Zephyr checkout is older than the version
   the framework pins. Update it with ``make -C "$WORKSPACE" install-sdk-deps``;
   see `Workspace Commands`_.

   The APSS build cross-compiles against ``ALIF_APSS_SYSROOT``; if it fails
   before compiling the application, check that the activated workspace
   supplies the E8 Linux toolchain and sysroot. ``MinSizeRel`` keeps the
   program small, because it must fit in the Linux root filesystem.

#. **Create the Linux images.**

   Add the framework's devicetree overlay to Alif's prebuilt devicetree, then
   repack the prebuilt root filesystem with the APSS program:

   .. shell::

      $board="$DATAX_RT_FRAMEWORK_ROOT/lib/target/alif/ae822fa0e5597ls0/ensemble_e8_dk"
      $mkdir -p build/images
      $"$board/linux/mkdtb.sh" "$ALIF_APSS_IMAGES/BASE_IMAGES/devkit-e8.dtb" \
        build/images/devkit-e8.dtb
      $cp build/apss/app build/images/e8-linux-chain
      $"$board/linux/mkrootfs.sh" \
        "$ALIF_APSS_IMAGES/TINY_IMAGES/alif-tiny-image-devkit-e8.rootfs.cramfs-xip" \
        build/images/rootfs.cramfs-xip build/images/e8-linux-chain

   The root filesystem starts the APSS program at boot.

#. **Flash Linux and both M55 images.**

   Flash every image in one operation:

   .. shell::

      $"$board/scripts/flash.sh" \
        --bl32 "$ALIF_APSS_IMAGES/BASE_IMAGES/bl32.bin" \
        --kernel "$ALIF_APSS_IMAGES/BASE_IMAGES/xipImage" \
        --dtb build/images/devkit-e8.dtb \
        --rootfs build/images/rootfs.cramfs-xip \
        --he build/he/zephyr/zephyr.bin \
        --hp build/hp/zephyr/zephyr.bin

   The E8 boots its cores from one package, and each flash replaces that
   whole package. Flashing only one image would leave the other cores on
   default images. If more than one J-Link is attached, set ``ALIF_JLINK_SN``
   to the DevKit probe's serial number; the script lists the serial numbers it
   finds.

#. **Start the PC host and check the result.**

   Reset the DevKit, then wait for Linux to boot and create its USB serial
   gadget:

   .. shell::

      $"$board/scripts/reset.sh"
      $ls /dev/serial/by-id/*Gadget_Serial*-if02

   Repeat the ``ls`` command until it lists the gadget's second port. Start
   the PC receiver on that port:

   .. shell::

      $./build/pc/app /dev/serial/by-id/usb-Linux_*_Gadget_Serial_v2.4-if02

   After the other hosts connect, the PC prints periodic sink output.

   You see:

   .. code-block:: text

      1000 blocks, peak 0.200000

   Log prefixes and the exact floating-point value can vary. A peak near
   ``0.2`` is expected from the ``0.8`` sine amplitude followed by two gains
   of ``0.5``. The sink logs once per thousand blocks, so allow the pipeline
   time to start. This runtime result requires the physical DevKit; the build
   steps alone do not verify that Linux, the M55 cores, and the PC connected
   successfully.

   Press ``Ctrl+C`` to stop the PC host. The board continues running; reset
   or power it off to stop the firmware. The hosts accept the PC once per
   boot, so run ``reset.sh`` again before starting a new receiver.

   .. tip::

      To read an M55 core's console, run ``"$board/scripts/rtt-view.sh"
      build/hp`` or pass ``build/he``.

What You Built
--------------

You built firmware for the two M55 cores, a Linux application, and a PC host,
created the Linux images, flashed them together, and read the sink's peak on
the PC. A peak near ``0.2`` shows that samples crossed all four hosts.

Code Walkthrough
----------------

The pipeline in |host_config.hpp| sends one chain across four hosts. The
source and node parameters shown below are defined in the shared pipeline
configuration:

.. code-block:: cpp

   {.id = NodeSineWave, .host = HostHe, .parameters = {
       {.name = "frequency", .value = "250"},
       {.name = "amplitude", .value = "0.8"},
       {.name = "sample_rate", .value = "8000"},
       {.name = "num_samples", .value = "256"},
   }},
   {.id = NodeGainHp, .host = HostHp,
    .parameters = {{.name = "scale_linear", .value = "0.5"}}},
   {.id = NodeGainA32, .host = HostA32,
    .parameters = {{.name = "scale_linear", .value = "0.5"}}},
   {.id = NodeSink, .host = HostPc},

The HE and HP communicate through shared-memory rings; the HP is the pipeline
manager and also hosts an IIO server on UART4. A second shared-memory link
connects the HP to Linux on the APSS. The Linux application connects to the PC
sink over the DevKit's USB serial gadget. `Pipeline Architecture`_ explains
how the manager coordinates hosts and transports carry blocks between them.

|main_rtss_he.cpp| and |main_rtss_hp.cpp| contain the M55 host entry points.
|main_a32.cpp| connects the Linux host to shared memory and the USB gadget;
|main_pc.cpp| starts the PC sink. ``DXRT_TARGET`` selects which entry point
|CMakeLists.txt| builds. The `Environment Variables`_ reference explains the
Alif toolchain and image paths.

Next Steps
----------

* `E8 M55 chain`_ is a smaller walkthrough using only the two M55 cores; it is
  the previous tutorial in this series.
* `Control a Pipeline from the Zephyr Shell`_ adds console commands to the
  parent host that owns the pipeline manager, here the HP core.
* `Environment Variables`_ lists the Alif toolchain and image paths.
* `IIO component reference`_ describes the server exposed by the HP manager.
* `Pipeline Architecture`_ explains how the manager coordinates hosts.
* Other ways to build: `Workspace Commands`_ covers the workspace ``make``
  commands and how this example's ``cim.mk`` joins them.

.. source-link-targets

.. _Development Workspace: ../../targets/datax-rt-framework/README.rst
.. _Workspace Commands: ../../targets/datax-rt-framework/doc/workspace-commands.rst
.. _Environment Variables: ../../doc/reference/environment-variables.rst
.. _E8 M55 chain: ../e8_m55_chain/README.rst
.. _Pipeline Architecture: ../../doc/explanation/pipeline-architecture.rst
.. _IIO component reference: ../../doc/api/components/iio.rst
.. _Control a Pipeline from the Zephyr Shell: ../../doc/user-guide/pipeline-shell.rst

.. |host_config.hpp| replace:: `host_config.hpp <src/host_config.hpp>`__
.. |main_rtss_he.cpp| replace:: `main_rtss_he.cpp <src/main_rtss_he.cpp>`__
.. |main_rtss_hp.cpp| replace:: `main_rtss_hp.cpp <src/main_rtss_hp.cpp>`__
.. |main_a32.cpp| replace:: `main_a32.cpp <src/main_a32.cpp>`__
.. |main_pc.cpp| replace:: `main_pc.cpp <src/main_pc.cpp>`__
.. |CMakeLists.txt| replace:: `CMakeLists.txt <CMakeLists.txt>`__
.. |CMakePresets.json| replace:: `CMakePresets.json <CMakePresets.json>`__
.. |cim.mk| replace:: `cim.mk <cim.mk>`__
