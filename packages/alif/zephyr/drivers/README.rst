.. Copyright (c) 2026 Analog Devices, Inc.
.. SPDX-License-Identifier: BSD-3-Clause

Alif drivers for upstream Zephyr
================================

For ``ensemble_e8_dk`` boards, ``../modules/modules.cmake`` fetches the Alif
drivers Zephyr 4.5 lacks at configure time and adds them, with the glue here,
as a Zephyr module. Nothing third-party is kept in this repository; everything
here is BSD-3-Clause.

Fetched
-------

- https://github.com/alifsemi/zephyr_alif at
  ``70e2551a24773cb03c7d55b04efbc695c87a3d9c`` (sdk-alif v2.4.0's pin), with
  its ``LICENSE``: the PDM driver (``drivers/audio/alif_pdm.c``, patched by
  ``alif_pdm.patch``, its header, Kconfig and binding), and the camera path's
  video drivers with their headers, Kconfig and bindings: the OV5675
  (``drivers/video/ov5675.c``), the CSI-2 receiver (``video_csi_dw.c``), the
  CPI (``video_alif.c``) and the D-PHY (``drivers/mipi_dphy/dphy_dw.c``).
  ``ov5675.patch``, ``video_csi_dw.patch``, ``video_alif.patch`` and
  ``video_alif_h.patch`` port them to the Zephyr 4.5 video API and accept
  ``-ENOSYS`` from ``clock_control_set_rate()``; nothing else is changed.
- https://github.com/alifsemi/sdk-alif at v2.4.0
  (``89c99e75d323fa0e7cb60b1495d5d94970da2b9a``): the DevKit microphones' PDM
  settings, extracted from the ``dmic_alif`` sample into
  ``include/alif_pdm_dk_mic_coefs.h``.
- Zephyr main (https://github.com/zephyrproject-rtos/zephyr) at
  ``54db3d29c3f51ab8ac698a1c9e235cbf66a202f0``, PR #122043: the Ethernet
  driver and its binding, and the devicetree and clock IDs it adds, extracted
  into ``dts/arm/alif/ensemble_e8_dk_eth.dtsi`` and ``dxrt-alif-eth-clocks.h``.
  Skipped once Zephyr has the driver (4.6), when the dtsi is empty.

Upstream has no PDM node: the ``dxrt-alif-pdm`` snippet adds one, with the
DevKit's mic pins and a clock ID in upstream's syntax. Nor camera nodes:
``alif/ensemble_e8_camera.dtsi`` adds the D-PHY, CSI-2 receiver and CPI,
disabled, with clock IDs in upstream's syntax (``dxrt-alif-camera-clocks.h``).

Usage
-----

- PDM: the ``dxrt-alif-pdm`` snippet and ``CONFIG_AUDIO_DMIC=y``. No DMA (it
  needs Alif's event router driver): the driver runs in IRQ/FIFO mode.
- Ethernet: ``#include <alif/ensemble_e8_dk_eth.dtsi>``, enable ``eth``,
  ``mdio`` and ``phy``, ``CONFIG_ETH_DRIVER=y``.
- Camera: ``#include <alif/ensemble_e8_camera.dtsi>``, enable ``dphy``,
  ``csi`` and ``cam`` and connect their ports to the sensor's, as
  ``examples/e8_camera/app.overlay`` does; ``CONFIG_VIDEO=y`` and
  ``CONFIG_VIDEO_ALIF_CAM_EXTENDED=y`` (the CPI's AXI port, with a ``port@1``
  on ``cam``).

Offline builds: point ``DXRT_ALIF_ZEPHYR_DIR``, ``DXRT_ALIF_SDK_DIR`` and
``DXRT_ALIF_ZEPHYR_MAIN_DIR`` at checkouts at those commits. Mirrors:
``DXRT_ALIF_ZEPHYR_URL``, ``DXRT_ALIF_SDK_URL`` and
``DXRT_ALIF_ZEPHYR_MAIN_URL``, the base of ``<url>/<commit>/<path>``.
