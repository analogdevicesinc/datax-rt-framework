/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include "core/pipeline.hpp"

// Ensemble E8 DevKit, RTSS-HP only: the two onboard PDM microphones -> a level sink.
// The IIO server on UART4 can tap any node's output.

namespace ADI::dxrt {

enum MicNodeId : NodeId
{
    NodeMic = 1,
    NodeLevel = 2,
    NodeIioTap = 3,
};

inline const Pipeline PIPELINE{
    .name = "Mic Chain",
    .chains = {
        {
            .id = 1,
            .name = "MicChain",
            .nodes = {
                {.id = NodeMic,
                 .parameters =
                     {
                         // The DevKit's onboard microphones
                         {.name = "channels", .value = "4;5"},
                         {.name = "num_samples", .value = "256"},
                         // PDM_MODE_STANDARD_VOICE_512_CLK_FRQ 8000Hz samplerate
                         {.name = "mode", .value = "1"},
                     }},
                {.id = NodeLevel},
            },
        },
    },
};

} // namespace ADI::dxrt
