/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

namespace ADI::dxrt {

// MicroNet's classes (Google Speech Commands), in output order
inline constexpr const char* MICRONET_LABELS[] = {
    "down",
    "go",
    "left",
    "no",
    "off",
    "on",
    "right",
    "stop",
    "up",
    "yes",
    "_silence_",
    "_unknown_",
};
inline constexpr uint32_t MICRONET_NUM_CLASSES =
    sizeof(MICRONET_LABELS) / sizeof(MICRONET_LABELS[0]);
inline constexpr uint32_t MICRONET_SILENCE = 10;
inline constexpr uint32_t MICRONET_UNKNOWN = 11;

} // namespace ADI::dxrt
