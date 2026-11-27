/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <stdio.h>

// Cortex-M4 fault handlers for MAX32690 (no-OS / bare-metal).
//
// Include from exactly ONE translation unit per application (the main file).
// These are strong symbol overrides of the weak Default_Handler spin-loop in the
// MAX32690 startup vector table. They dump the stacked exception frame and fault
// status registers to the console, making crashes observable instead of silent.

extern "C" {

// NOLINTNEXTLINE(readability-identifier-naming)
inline __attribute__((used)) void dxrt_fault_report(const char* name, const uint32_t* frame)
{
    printf("[ERR][fault] %s\n", name);
    printf(
        "[ERR][fault] R0 =%08x R1 =%08x R2 =%08x R3=%08x\n",
        static_cast<unsigned>(frame[0]),
        static_cast<unsigned>(frame[1]),
        static_cast<unsigned>(frame[2]),
        static_cast<unsigned>(frame[3])
    );
    printf(
        "[ERR][fault] R12=%08x LR =%08x PC =%08x xPSR=%08x\n",
        static_cast<unsigned>(frame[4]),
        static_cast<unsigned>(frame[5]),
        static_cast<unsigned>(frame[6]),
        static_cast<unsigned>(frame[7])
    );
    // SCB fault status registers (Cortex-M4)
    printf(
        "[ERR][fault] CFSR=%08x HFSR=%08x MMFAR=%08x BFAR=%08x\n",
        static_cast<unsigned>(*reinterpret_cast<volatile uint32_t*>(0xE000ED28)),
        static_cast<unsigned>(*reinterpret_cast<volatile uint32_t*>(0xE000ED2C)),
        static_cast<unsigned>(*reinterpret_cast<volatile uint32_t*>(0xE000ED34)),
        static_cast<unsigned>(*reinterpret_cast<volatile uint32_t*>(0xE000ED38))
    );
    while (true) {}
}

// NOLINTBEGIN(readability-identifier-naming)
#define DXRT_FAULT_HANDLER(name) \
    __attribute__((used)) void name##_c(const uint32_t* frame) \
    { \
        dxrt_fault_report(#name, frame); \
    } \
    __attribute__((naked)) void name() \
    { \
        __asm volatile( \
            "tst lr, #4        \n" \
            "ite eq            \n" \
            "mrseq r0, msp     \n" \
            "mrsne r0, psp     \n" \
            "b " #name "_c     \n" \
        ); \
    }

DXRT_FAULT_HANDLER(HardFault_Handler)
DXRT_FAULT_HANDLER(MemManage_Handler)
DXRT_FAULT_HANDLER(BusFault_Handler)
DXRT_FAULT_HANDLER(UsageFault_Handler)
// NOLINTEND(readability-identifier-naming)

#undef DXRT_FAULT_HANDLER

} // extern "C"
