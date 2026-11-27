# Copyright (c) 2026 Analog Devices, Inc.
# SPDX-License-Identifier: BSD-3-Clause

find_package(DataxRtFramework 0.4.0 CONFIG REQUIRED)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ethos_models.cmake")

# Headers are included as "alif/modules/..."
set(ALIF_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# Inference on the RTSS cores' Ethos-U55s. The app enables TFLM and the NPU driver
# (CONFIG_TENSORFLOW_LITE_MICRO, CONFIG_ETHOS_U, CONFIG_ETHOS_U55_<MACs>), adds the NPU's
# devicetree node (dts/arm/alif/ensemble_e8_rtss_npu.dtsi) and builds its models in with
# alif_ethos_models().
register_module(
    NAMESPACE alif
    NAME ethos_inference
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ethos_inference_node.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ethos_npu_remap.c
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ethos_inference_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ethos_model.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/ethos_ops.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)

# The onboard PDM microphones (the dxrt-alif-pdm snippet, CONFIG_AUDIO_DMIC=y)
register_module(
    NAMESPACE alif
    NAME pdm
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/alif_pdm_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/alif_pdm_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAMESPACE alif
    NAME level_sink
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/level_sink_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)

# MicroNet's MFCC front end and labels
register_module(
    NAMESPACE alif
    NAME micronet_mfcc
    SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/micronet/mfcc.cpp
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/micronet/mfcc.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/micronet/micronet_labels.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
)

# MicroNet on the NPU, and the speech gate built on it
register_module(
    NAMESPACE alif
    NAME micronet
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/micronet/micronet_classifier.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/micronet/micronet_vad_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/micronet/micronet_classifier.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/micronet/micronet_vad_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    MODULE_DEPENDENCIES alif::ethos_inference alif::micronet_mfcc
    REQUIRES_PLATFORM zephyr
)

# The DevKit's LED0 (aliases led1, led2)
register_module(
    NAMESPACE alif
    NAME leds
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/leds.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAMESPACE alif
    NAME vad_control
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/vad_control_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/vad_control_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    MODULE_DEPENDENCIES alif::leds alif::micronet_mfcc
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAMESPACE alif
    NAME kws
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/kws/kws_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/kws/kws_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    MODULE_DEPENDENCIES alif::micronet alif::leds
    REQUIRES_PLATFORM zephyr
)

# Needs alif/ensemble_e8_camera.dtsi
register_module(
    NAMESPACE alif
    NAME camera
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/camera/camera_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/camera/camera_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAMESPACE alif
    NAME bayer_bin
    HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/bayer_bin_node.hpp
        ${CMAKE_CURRENT_SOURCE_DIR}/rgb8.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
)

# Person detection on the NPU: fits the RGB frame into the model input, runs the detector in an
# EthosInferenceNode it owns (three outputs), then threshold + NMS. Like ethos_inference, needs the NPU's devicetree node and the
# model built in with alif_ethos_models().
register_module(
    NAMESPACE alif
    NAME person_detect
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/person/person_detect_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/person/person_detect_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    MODULE_DEPENDENCIES alif::ethos_inference alif::bayer_bin
    REQUIRES_PLATFORM zephyr
)

register_module(
    NAMESPACE alif
    NAME udp_frame_sink
    ZEPHYR_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/udp_frame_sink_node.cpp
    ZEPHYR_HEADERS
        ${CMAKE_CURRENT_SOURCE_DIR}/zephyr/udp_frame_sink_node.hpp
    INCLUDE_DIRS ${ALIF_INCLUDE_DIR}
    REQUIRES_PLATFORM zephyr
)
