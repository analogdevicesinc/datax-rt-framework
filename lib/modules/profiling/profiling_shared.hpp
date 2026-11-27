/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

// Internal header shared by all profiling backends.
// Not part of the public API — do not include from application code.

#pragma once

#include <stdint.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

#ifndef DXRT_PROFILING_BUFFER_SIZE
#    define DXRT_PROFILING_BUFFER_SIZE 4096
#endif

#ifndef DXRT_PROFILING_MAX_SCOPES
#    define DXRT_PROFILING_MAX_SCOPES 32
#endif

#ifndef DXRT_PROFILING_MAX_SEGMENT_RECORDS
#    define DXRT_PROFILING_MAX_SEGMENT_RECORDS 16
#endif

#ifndef DXRT_PROFILING_SNAPSHOT_INTERVAL_MS
#    define DXRT_PROFILING_SNAPSHOT_INTERVAL_MS 1000
#endif

#ifndef DXRT_PROFILING_SAMPLE_EVERY_N
#    define DXRT_PROFILING_SAMPLE_EVERY_N 1
#endif

#define DRAIN_THRESHOLD (DXRT_PROFILING_BUFFER_SIZE * 3 / 4)

struct TraceRecord
{
    const char* name;
    uint32_t start_us;
    uint32_t duration_us;
};

struct SegmentStaging
{
    TraceRecord records[DXRT_PROFILING_MAX_SEGMENT_RECORDS];
    int count = 0;
};

#ifdef DXRT_PROFILING_CTF

#    define CTF_TYPE_NAME 0
#    define CTF_TYPE_TRACE 1
#    define CTF_NAME_LEN 16

struct CtfNameRecord
{
    uint8_t type; // CTF_TYPE_NAME
    uint8_t id;
    char name[CTF_NAME_LEN];
} __attribute__((packed));

struct CtfRecord
{
    uint8_t type; // CTF_TYPE_TRACE
    uint8_t id;
    uint32_t timestamp_us;
    uint32_t duration_us;
} __attribute__((packed));

struct CtfNameEntry
{
    char name[CTF_NAME_LEN];
    uint8_t id;
};

static CtfNameEntry s_name_table[DXRT_PROFILING_MAX_SCOPES];
static int s_name_count = 0;
static uint8_t s_ctf_id_base = 0;

// Buffer for names -> binary protocol does not send name for every trace, only an id; names are
// sent only once, and then they are looked up by id for less overhead dont need this for plaintext
// protocol, names are sent for every trace;
static uint8_t s_name_buf[DXRT_PROFILING_MAX_SCOPES * sizeof(CtfNameRecord)];
static uint32_t s_name_wp = 0;

static uint8_t get_or_register_id_locked(const char* name)
{
    // helper function for binary protocol, assigns each name an id the first time its encountered,
    // then returns the id on subsequent calls
    // returns UINT8_MAX on overflow (caller must drop the record)
    for (int i = 0; i < s_name_count; ++i) {
        if (strncmp(s_name_table[i].name, name, CTF_NAME_LEN - 1) == 0) {
            return s_name_table[i].id;
        }
    }

    if (s_name_count >= DXRT_PROFILING_MAX_SCOPES) {
        return UINT8_MAX;
    }

    auto id = static_cast<uint8_t>(s_ctf_id_base + s_name_count);
    strncpy(s_name_table[s_name_count].name, name, CTF_NAME_LEN - 1);
    s_name_table[s_name_count].name[CTF_NAME_LEN - 1] = '\0';
    s_name_table[s_name_count].id = id;
    s_name_count++;
    CtfNameRecord nr;
    nr.type = CTF_TYPE_NAME;
    nr.id = id;
    strncpy(nr.name, name, CTF_NAME_LEN - 1);
    nr.name[CTF_NAME_LEN - 1] = '\0';
    // if we got here, it means the name was not previously cached;
    // so we created a new id for the name, and now we should write the name
    // to the name buffer, so we can send it over UART
    if (s_name_wp + sizeof(nr) <= sizeof(s_name_buf)) {
        memcpy(s_name_buf + s_name_wp, &nr, sizeof(nr));
        s_name_wp += sizeof(nr);
    }
    return id;
}

#endif // DXRT_PROFILING_CTF
