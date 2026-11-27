/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#ifdef DXRT_PROFILING_ENABLED

namespace ADI::dxrt {

void profiling_init(uint32_t host_id = 0);
void profiling_trace_end(const char* name, uint32_t start_us, uint32_t duration_us);
void profiling_segment_commit();
void profiling_segment_begin();
void profiling_mem_snapshot(const char* label);
void profiling_stack_mark();
uint32_t profiling_timestamp_us();

// RAII helpers

struct ScopeTrace
{
    const char* m_name;
    uint32_t m_start_us;

    explicit ScopeTrace(const char* name) : m_name(name), m_start_us(profiling_timestamp_us()) {}

    ~ScopeTrace()
    {
        profiling_trace_end(m_name, m_start_us, profiling_timestamp_us() - m_start_us);
    }

    ScopeTrace(const ScopeTrace&) = delete;
    ScopeTrace& operator=(const ScopeTrace&) = delete;
};

struct SegmentTrace
{
    const char* m_name;
    uint32_t m_start_us;

    explicit SegmentTrace(const char* name) : m_name(name), m_start_us(profiling_timestamp_us())
    {
        profiling_segment_begin();
    }

    ~SegmentTrace()
    {
        profiling_trace_end(m_name, m_start_us, profiling_timestamp_us() - m_start_us);
        profiling_segment_commit();
    }

    SegmentTrace(const SegmentTrace&) = delete;
    SegmentTrace& operator=(const SegmentTrace&) = delete;
};

} // namespace ADI::dxrt

// Public macros (enabled path)

#    define DXRT_PROFILING_INIT(...) ADI::dxrt::profiling_init(__VA_ARGS__)

// force __LINE__ to expand instead of pasting literal token
#    define DXRT_CONCAT_IMPL_(a, b) a##b
#    define DXRT_CONCAT_(a, b) DXRT_CONCAT_IMPL_(a, b)

#    define DXRT_TRACE_SEGMENT(name) \
        ADI::dxrt::SegmentTrace DXRT_CONCAT_(_dxrt_seg_, __LINE__) \
        { \
            (name) \
        }

#    define DXRT_TRACE_SCOPE_CSTR(name) \
        ADI::dxrt::ScopeTrace DXRT_CONCAT_(_dxrt_scope_, __LINE__) \
        { \
            (name) \
        }

#    define DXRT_MEM_SNAPSHOT(label) ADI::dxrt::profiling_mem_snapshot(label)
#    define DXRT_STACK_MARK() ADI::dxrt::profiling_stack_mark()

#else // !DXRT_PROFILING_ENABLED

// No-op macros (disabled path — zero code size, zero runtime cost)

#    define DXRT_PROFILING_INIT(...) \
        do { \
        } while (0)
#    define DXRT_TRACE_SEGMENT(name) \
        do { \
        } while (0)
#    define DXRT_TRACE_SCOPE_CSTR(name) \
        do { \
        } while (0)
#    define DXRT_MEM_SNAPSHOT(label) \
        do { \
        } while (0)
#    define DXRT_STACK_MARK() \
        do { \
        } while (0)

#endif // DXRT_PROFILING_ENABLED
