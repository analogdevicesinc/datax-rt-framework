/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/profiling/profiling.hpp"
#include "modules/profiling/profiling_shared.hpp"

#ifdef DXRT_PROFILING_ENABLED

#    include <malloc.h>
#    include <stddef.h>
#    include <stdint.h>
#    include <stdio.h>
#    include <string.h>

#    ifdef __clang__
// clang defines __GNUC__, so core_cm4.h uses the GCC branch to compute __FPU_USED.
// With -mfpu=fpv4-sp-d16 -mfloat-abi=hard the flags define __VFP_FP__ but not
// __SOFTFP__, so core_cm4.h would set __FPU_USED=1 and include the 'vfpcc' asm
// in core_cmFunc.h that clang does not recognise. Defining __SOFTFP__ makes
// core_cm4.h take the soft-float path and set __FPU_USED=0 instead.
// The actual build uses arm-none-eabi-g++, so this guard is analysis-only.
#        define __SOFTFP__
#    endif
extern "C" {
#    include "maxim_uart.h"
#    include "mxc_sys.h"
#    include "no_os_uart.h"
#    include "tmr.h"
}
#    include "core_cm4.h"

// UART device ID used for profiling output. Override to avoid conflicting with
// other UART users in the application.
#    ifndef DXRT_PROFILING_BM_UART_ID
#        define DXRT_PROFILING_BM_UART_ID 0
#    endif

#    ifndef DXRT_PROFILING_BM_BAUD
#        define DXRT_PROFILING_BM_BAUD 115200
#    endif


static uint32_t s_core_id = 0;

static SegmentStaging s_stage;

static uint8_t s_buf[DXRT_PROFILING_BUFFER_SIZE];
static uint32_t s_wp = 0;
static uint32_t s_drop_count = 0;
static uint32_t s_poll_count = 0;


static no_os_uart_desc* s_uart_desc = nullptr;

static max_uart_init_param s_uart_extra = {
    .flow = MAX_UART_FLOW_DIS,
    .vssel = {},
};

static no_os_uart_init_param s_uart_ip = {
    .device_id = DXRT_PROFILING_BM_UART_ID,
    .irq_id = 0,
    .asynchronous_rx = false,
    .baud_rate = DXRT_PROFILING_BM_BAUD,
    .size = NO_OS_UART_CS_8,
    .parity = NO_OS_UART_PAR_NO,
    .stop = NO_OS_UART_STOP_1_BIT,
    .platform_ops = &max_uart_ops,
    .extra = &s_uart_extra,
};

static void uart_flush(const uint8_t* data, uint32_t len)
{
    if (s_uart_desc == nullptr || len == 0) {
        return;
    }
    no_os_uart_write(s_uart_desc, data, len);
}

static void emit(const void* data, int len)
{
    if (len > 0 && s_wp + static_cast<uint32_t>(len) <= DXRT_PROFILING_BUFFER_SIZE) {
        memcpy(s_buf + s_wp, data, static_cast<uint32_t>(len));
        s_wp += static_cast<uint32_t>(len);
    }
}

static void drain()
{
#    ifdef DXRT_PROFILING_CTF
    if (s_name_wp > 0) {
        uart_flush(s_name_buf, s_name_wp);
        s_name_wp = 0;
    }
#    endif
    if (s_wp > 0) {
        uart_flush(s_buf, s_wp);
        s_wp = 0;
    }
}

static void write_record(const char* name, uint32_t start_us, uint32_t duration_us)
{
#    ifdef DXRT_PROFILING_CTF
    CtfRecord rec;
    rec.type = CTF_TYPE_TRACE;
    rec.id = get_or_register_id_locked(name);
    rec.timestamp_us = start_us;
    rec.duration_us = duration_us;
    if (rec.id != UINT8_MAX) {
        emit(&rec, sizeof(rec));
    }
#    else
    char line[80];
    int len = snprintf(
        line,
        sizeof(line),
        "[TRACE] %s t=%u dur=%u us\n",
        name,
        (unsigned) start_us,
        (unsigned) duration_us
    );
    if (len > (int) (sizeof(line) - 1)) {
        len = (int) (sizeof(line) - 1);
    }
    emit(line, len);
#    endif
}

static uint32_t s_timer_freq_hz = 0;
static uint32_t s_last_snapshot_us = 0;
static bool s_use_dwt = false;

static void timer_init()
{
    // maxim timer init

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    *reinterpret_cast<volatile uint32_t*>(0xE0001FB0) = 0xC5ACCE55;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    if (!(DWT->CTRL & DWT_CTRL_NOCYCCNT_Msk)) {
        // DWT cycle counter available
        s_use_dwt = true;
        s_timer_freq_hz = SystemCoreClock;
        return;
    }

    // MXC_TMR0 path
    s_use_dwt = false;
    s_timer_freq_hz = SystemCoreClock / 2;
    mxc_tmr_cfg_t cfg = {};
    cfg.pres = MXC_TMR_PRES_1;
    cfg.mode = MXC_TMR_MODE_CONTINUOUS;
    cfg.bitMode = MXC_TMR_BIT_MODE_32;
    cfg.clock = MXC_TMR_APB_CLK;
    cfg.cmp_cnt = 0xFFFFFFFF;
    cfg.pol = 0;
    MXC_TMR_Init(MXC_TMR0, &cfg, false);
    MXC_TMR_Start(MXC_TMR0);
}

extern "C" {
extern char _ebss;
extern char __HeapLimit;
extern char __StackTop;
}

// ---------------------------------------------------------------------------
// Public backend
// ---------------------------------------------------------------------------

namespace ADI::dxrt {

void profiling_init(uint32_t host_id)
{
    s_core_id = host_id;
#    ifdef DXRT_PROFILING_CTF
    s_ctf_id_base = static_cast<uint8_t>(host_id * DXRT_PROFILING_MAX_SCOPES);
#    endif
    timer_init();
    no_os_uart_init(&s_uart_desc, &s_uart_ip);
    if (s_uart_desc == nullptr) {
        return;
    }
}

uint32_t profiling_timestamp_us()
{
    uint32_t cycles = s_use_dwt ? DWT->CYCCNT : MXC_TMR0->cnt;
    return static_cast<uint32_t>(static_cast<uint64_t>(cycles) * 1000000ULL / s_timer_freq_hz);
}

static bool s_sample_this_poll = false;

void profiling_segment_begin()
{
    s_stage.count = 0;
#    if DXRT_PROFILING_SAMPLE_EVERY_N > 0
    s_sample_this_poll = (s_poll_count % DXRT_PROFILING_SAMPLE_EVERY_N == 0);
#    else
    s_sample_this_poll = false;
#    endif
    s_poll_count++;
}

void profiling_trace_end(const char* name, uint32_t start_us, uint32_t duration_us)
{
    if (!s_sample_this_poll) {
        return;
    }
    if (s_stage.count < DXRT_PROFILING_MAX_SEGMENT_RECORDS) {
        s_stage.records[s_stage.count++] = {
            .name = name, .start_us = start_us, .duration_us = duration_us
        };
    }
}

void profiling_segment_commit()
{
#    if DXRT_PROFILING_SNAPSHOT_INTERVAL_MS > 0
    uint32_t now_us = profiling_timestamp_us();
    uint32_t interval_us = static_cast<uint32_t>(DXRT_PROFILING_SNAPSHOT_INTERVAL_MS) * 1000u;
    if (now_us - s_last_snapshot_us >= interval_us) {
        s_last_snapshot_us = now_us;
        profiling_mem_snapshot("auto");
        profiling_stack_mark();
    }
#    endif

    if (s_stage.count == 0) {
        if (s_wp >= DRAIN_THRESHOLD) {
            drain();
        }
        return;
    }

    uint32_t needed = 0;
#    ifdef DXRT_PROFILING_CTF
    needed = sizeof(CtfRecord) * static_cast<uint32_t>(s_stage.count);
#    else
    needed = 80u * static_cast<uint32_t>(s_stage.count);
#    endif

    if (s_wp + needed > DXRT_PROFILING_BUFFER_SIZE) {
        s_drop_count++;
        s_stage.count = 0;
        return;
    }

    for (int i = 0; i < s_stage.count; ++i) {
        write_record(
            s_stage.records[i].name, s_stage.records[i].start_us, s_stage.records[i].duration_us
        );
    }
    s_stage.count = 0;

    if (s_wp >= DRAIN_THRESHOLD) {
        drain();
    }
}

void profiling_mem_snapshot(const char* label)
{
    struct mallinfo mi = mallinfo();
    auto live = static_cast<uint32_t>(mi.uordblks);

#    ifdef DXRT_PROFILING_CTF
    char heap_name[CTF_NAME_LEN];
    snprintf(heap_name, sizeof(heap_name), "heap[0]");
    CtfRecord rec;
    rec.type = CTF_TYPE_TRACE;
    rec.id = get_or_register_id_locked(heap_name);
    rec.timestamp_us = profiling_timestamp_us();
    rec.duration_us = live;
    if (rec.id != UINT8_MAX) {
        emit(&rec, sizeof(rec));
    }
#    else
    auto fragmented = static_cast<uint32_t>(mi.fordblks);
    auto arena = static_cast<uint32_t>(mi.arena);
    auto capacity = static_cast<uint32_t>(&__HeapLimit - &_ebss);
    char line[96];
    int len = snprintf(
        line,
        sizeof(line),
        "[MEM] %s live=%u frag=%u arena=%u cap=%u\n",
        label,
        (unsigned) live,
        (unsigned) fragmented,
        (unsigned) arena,
        (unsigned) capacity
    );
    if (len > (int) (sizeof(line) - 1)) {
        len = (int) (sizeof(line) - 1);
    }
    emit(line, len);
#    endif
    if (s_wp >= DRAIN_THRESHOLD) {
        drain();
    }
}

void profiling_stack_mark()
{
    uint32_t sp = 0;
    // NOLINTNEXTLINE
    __asm volatile("mov %0, sp" : "=r"(sp));
    uint32_t used = reinterpret_cast<uint32_t>(&__StackTop) - sp;

#    ifdef DXRT_PROFILING_CTF
    char stk_name[CTF_NAME_LEN];
    snprintf(stk_name, sizeof(stk_name), "stk:main");
    CtfRecord rec;
    rec.type = CTF_TYPE_TRACE;
    rec.id = get_or_register_id_locked(stk_name);
    rec.timestamp_us = profiling_timestamp_us();
    rec.duration_us = used;
    if (rec.id != UINT8_MAX) {
        emit(&rec, sizeof(rec));
    }
#    else
    char line[64];
    int len = snprintf(line, sizeof(line), "[STACK] main: used=%u\n", (unsigned) used);
    if (len > (int) (sizeof(line) - 1)) {
        len = (int) (sizeof(line) - 1);
    }
    emit(line, len);
#    endif
    if (s_wp >= DRAIN_THRESHOLD) {
        drain();
    }
}

} // namespace ADI::dxrt

#endif // DXRT_PROFILING_ENABLED
