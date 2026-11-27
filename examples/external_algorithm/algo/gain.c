/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "gain.h"

P_gain_T gain_P = {2.0F};
real32_T gain_In1;
real32_T gain_Out1;

void gain_initialize(void)
{
    gain_Out1 = 0.0F;
}

void gain_step(void)
{
    gain_Out1 = gain_P.k * gain_In1;
}

void gain_terminate(void) {}
