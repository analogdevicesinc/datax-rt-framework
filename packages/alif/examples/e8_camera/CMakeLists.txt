# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.31)

set(DXRT_PLATFORM "zephyr" CACHE STRING "Framework platform layer")
set(DXRT_TARGET "ensemble_e8_dk/ae822fa0e5597ls0/rtss_hp" CACHE STRING "Target board/SoC/subsystem")
set(DXRT_LOG_LEVEL "3" CACHE STRING "Optional log level (0-4); defaults to 3 (informational)")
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

project(e8_camera LANGUAGES C CXX)

target_link_libraries(app PRIVATE
    alif::camera
    alif::bayer_bin
    alif::person_detect
    alif::udp_frame_sink
    dxrt::pipeline_shell
)

target_sources(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/main_rtss_hp.cpp)

# Synaptics' person detector (Hugging Face, Apache-2.0 per its model card), downloaded once into
# DXRT_ETHOS_MODEL_DIR at a pinned revision
if(NOT DXRT_ETHOS_MODEL_DIR)
    set(DXRT_ETHOS_MODEL_DIR "${CMAKE_BINARY_DIR}/ethos_models")
endif()
alif_fetch_model(person_detection_256x480
    "https://huggingface.co/Synaptics/sr100_person_detection_256x480/resolve/b0a79669792d80782d5591fafd177eaf586fae8e/person_detection_sram%28256x480%29.tflite"
    e5e7d23bcbe6795f2259d22c630920cb06c0e3258aceefb82deb796a98007049
    "Hugging Face (Synaptics/sr100_person_detection_256x480)")

# At 1.2 MiB the model doesn't fit the HP's ITCM next to the code: flash.sh writes it to MRAM
# (ethos/xip_images.txt) and the NPU reads it there. Vela maps all its operators to the U55
# (CPU operators = 0 in ethos/<model>/vela.log), so no CPU kernels: each would cost ITCM, which
# this image fills.
alif_ethos_models(ACCELERATOR ethos-u55-256
    MODELS person_detection_256x480@0x80400000
    CPU_OPS)
