/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef UTILS_H_

// maxim math.h is missing pow function
double pow(double x, double y)
{
    double output = 1;
    for (int i = 0; i < y; i++) {
        output *= x;
    }
    return output;
}
#endif /* UTILS_H_ */