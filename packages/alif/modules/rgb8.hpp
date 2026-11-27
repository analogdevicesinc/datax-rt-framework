/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

namespace ADI::dxrt {

// An 8-bit RGB pixel: an image buffer's element when its element_size is 3 (BayerBinNode's rgb
// format, one channel per row)
struct Rgb8
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

static_assert(sizeof(Rgb8) == 3);

} // namespace ADI::dxrt
