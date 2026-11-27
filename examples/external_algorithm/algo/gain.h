/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef GAIN_H
#define GAIN_H

/* Embedded Coder output includes "rtwtypes.h" for this type instead. */
typedef float real32_T;

typedef struct
{
    real32_T k;
} P_gain_T;

extern P_gain_T gain_P; /* tunable parameter */
extern real32_T gain_In1; /* root input */
extern real32_T gain_Out1; /* root output */

void gain_initialize(void);
void gain_step(void);
void gain_terminate(void);

#endif
