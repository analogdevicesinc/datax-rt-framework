/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "core/pipeline.hpp"

// OV5675 camera -> 2x2 Bayer binning to RGB ->
// UDP preview to the PC (passed on) -> person
// detection on the HP's Ethos-U55 ->
// the boxes over UDP to the PC,
// numbered like the preview frames

namespace ADI::dxrt {

enum CameraNodeId : NodeId
{
    NodeCamera = 1,
    NodeBin = 2,
    NodeFrameSink = 3,
    NodeDetector = 4,
    NodeDetectionSink = 5,
};

// The OV5675's Bayer order in this mode: rggb, bggr, grbg or gbrg
constexpr const char* BAYER_PATTERN = "grbg";

constexpr const char* PERSON_MODEL = "person_detection_256x480";

inline const Pipeline PIPELINE{
    .name = "Camera Person Detection",
    .chains =
        {
            {
                .id = 1,
                .name = "PersonChain",
                .nodes =
                    {
                        {.id = NodeCamera},
                        {.id = NodeBin,
                         .parameters =
                             {
                                 {.name = "format", .value = "rgb"},
                                 {.name = "pattern", .value = BAYER_PATTERN},
                                 // White balance: raw sensor data is greenish
                                 {.name = "gain_r", .value = "1.47"},
                                 {.name = "gain_g", .value = "1.0"},
                                 {.name = "gain_b", .value = "2.34"},
                             }},
                        // Port 5014 (view_camera.py --rgb)
                        {.id = NodeFrameSink,
                         .parameters =
                             {
                                 {.name = "forward", .value = "true"},
                                 {.name = "scale", .value = "2"},
                             }},
                        {.id = NodeDetector,
                         .parameters =
                             {
                                 {.name = "model", .value = PERSON_MODEL},
                                 {.name = "threshold", .value = "0.5"},
                                 {.name = "iou", .value = "0.45"},
                                 {.name = "max_detections", .value = "20"},
                             }},
                        // Port 5015
                        {.id = NodeDetectionSink,
                         .parameters =
                             {
                                 {.name = "mode", .value = "block"},
                                 {.name = "local_port", .value = "5001"},
                                 {.name = "peer_port", .value = "5015"},
                             }},
                    },
            },
        },
    .host_names = {{HostId{0}, "RTSS-HP"}},
};

} // namespace ADI::dxrt
