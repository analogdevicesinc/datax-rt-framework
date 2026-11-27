# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

zephyr_include_directories(include)

# Only fetched while Zephyr lacks it, which then enables the same symbol itself
set(ETH_GLUE ${CMAKE_CURRENT_SOURCE_DIR}/drivers/ethernet/eth_alif_dwc_ether_qos.c)
if(NOT EXISTS ${ETH_GLUE})
    set(ETH_GLUE "")
endif()

if(CONFIG_ALIF_PDM OR (CONFIG_ETH_ALIF_DWC_ETHER_QOS AND ETH_GLUE) OR CONFIG_VIDEO_ALIF_CAM)
    zephyr_library_named(dxrt_alif_drivers)
    zephyr_library_sources_ifdef(CONFIG_ALIF_PDM drivers/audio/alif_pdm.c)
    if(CONFIG_ETH_ALIF_DWC_ETHER_QOS AND ETH_GLUE)
        zephyr_library_sources(${ETH_GLUE})
        zephyr_library_include_directories(${ZEPHYR_BASE}/drivers/ethernet/dwc_mac)
    endif()
    if(CONFIG_VIDEO_ALIF_CAM)
        zephyr_library_sources(drivers/video/alif_camera_init.c)
        zephyr_library_sources_ifdef(CONFIG_VIDEO_OV5675 drivers/video/ov5675.c)
        zephyr_library_sources_ifdef(CONFIG_VIDEO_MIPI_CSI2_DW drivers/video/video_csi_dw.c)
        zephyr_library_sources(drivers/video/video_alif.c)
        zephyr_library_sources_ifdef(CONFIG_MIPI_DPHY_DW drivers/mipi_dphy/dphy_dw.c)
        # video_common.h: VIDEO_DEVICE_DEFINE and the control helpers
        zephyr_library_include_directories(${ZEPHYR_BASE}/drivers/video)
    endif()
endif()
