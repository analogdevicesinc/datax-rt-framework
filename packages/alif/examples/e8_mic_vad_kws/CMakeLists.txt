# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "zephyr" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
# The HP reads the microphone
if(DXRT_TARGET MATCHES "/rtss_hp$")
    set(SNIPPET "dxrt-alif-pdm" CACHE STRING "Zephyr snippets")
endif()
if(NOT DATAX_RT_PACKAGE_PATH AND "$ENV{DATAX_RT_PACKAGE_PATH}" STREQUAL "")
    cmake_path(SET DATAX_RT_PACKAGE_PATH NORMALIZE "${CMAKE_CURRENT_LIST_DIR}/../..")
endif()
list(APPEND DXRT_REQUIRED_PACKAGE_IDS alif)

if(NOT "$ENV{DATAX_RT_FRAMEWORK_ROOT}" STREQUAL "")
    list(APPEND CMAKE_PREFIX_PATH "$ENV{DATAX_RT_FRAMEWORK_ROOT}")
else()
    list(APPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../..")
endif()
find_package(DataxRtFramework 0.4.0 REQUIRED)

project(e8_mic_vad_kws LANGUAGES C CXX)

target_link_libraries(app PRIVATE dxrt::shm_link alif::ethos_inference)

# Arm's MicroNet models (ML-Zoo, Apache-2.0), downloaded once into DXRT_ETHOS_MODEL_DIR
if(NOT DXRT_ETHOS_MODEL_DIR)
    set(DXRT_ETHOS_MODEL_DIR "${CMAKE_BINARY_DIR}/ethos_models")
endif()
# Each core builds in the model it runs. The KWS model doesn't fit next to the HP's code in its
# ITCM: flash.sh writes it to MRAM (xip_images.txt) and the NPU reads it there.
if(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_he")
    target_link_libraries(app PRIVATE alif::micronet)
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/main_rtss_he.cpp)
    alif_fetch_ml_zoo_model(kws_micronet_s keyword_spotting/micronet_small/tflite_int8
        0b04ee059edf9e392bb9b744a051f19818a662453b0fb4af825267f1a1937dae)
    alif_ethos_models(ACCELERATOR ethos-u55-128 MODELS kws_micronet_s)
elseif(DXRT_TARGET_SUBSYSTEM STREQUAL "rtss_hp")
    target_link_libraries(app PRIVATE alif::pdm alif::kws alif::leds alif::vad_control)
    target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/main_rtss_hp.cpp)
    alif_fetch_ml_zoo_model(kws_micronet_m keyword_spotting/micronet_medium/tflite_int8
        c1feed3af5dac44de7477fb4161670ba18a3fc06039e4a14da41b1c4dd454cb4)
    alif_ethos_models(ACCELERATOR ethos-u55-256 MODELS kws_micronet_m@0x80400000)
endif()
