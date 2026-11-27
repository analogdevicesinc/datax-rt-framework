/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/profiling/profiling.hpp"
#include "modules/profiling/profiling_shared.hpp"

#ifdef DXRT_PROFILING_ENABLED

#    include <zephyr/drivers/uart.h>
#    include <zephyr/kernel.h>
#    include <zephyr/sys/printk.h>
#    include <zephyr/sys/sys_heap.h>

#    include "core/logging.hpp"
#    if defined(CONFIG_COMMON_LIBC_MALLOC) && defined(CONFIG_SYS_HEAP_RUNTIME_STATS)
#        include <sys_malloc.h>
#    endif
DXRT_LOG_MODULE_REGISTER(dxrt_profiling, LOG_LEVEL_INF);

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

#    define DRAIN_STACK_SIZE 2048
#    define DRAIN_PRIORITY 5

struct ThreadCtx
{
    k_tid_t tid = nullptr;
    uint32_t poll_count = 0;
    bool sample_this_poll = false;
    SegmentStaging stage;
};

#    ifdef CONFIG_DYNAMIC_THREAD_POOL_SIZE
#        define MAX_THREAD_CTX CONFIG_DYNAMIC_THREAD_POOL_SIZE
#    else
#        define MAX_THREAD_CTX 4
#    endif
static ThreadCtx s_thread_ctx[MAX_THREAD_CTX];
static int s_thread_ctx_count = 0;
K_MUTEX_DEFINE(s_ctx_mutex);

static ThreadCtx s_dummy;
static ThreadCtx s_isr_dummy;

static ThreadCtx& get_thread_ctx()
{
    if (k_is_in_isr()) {
        return s_isr_dummy;
    }
    k_tid_t tid = k_current_get();
    k_mutex_lock(&s_ctx_mutex, K_FOREVER);
    for (int i = 0; i < s_thread_ctx_count; ++i) {
        if (s_thread_ctx[i].tid == tid) {
            k_mutex_unlock(&s_ctx_mutex);
            return s_thread_ctx[i];
        }
    }
    if (s_thread_ctx_count >= MAX_THREAD_CTX) {
        k_mutex_unlock(&s_ctx_mutex);
        DXRT_LOG_ERR(
            "[PROFILING] thread ctx table full (max %d); "
            "increase DXRT_PROFILING_MAX_THREAD_CTX",
            MAX_THREAD_CTX
        );
        return s_dummy;
    }
    int idx = s_thread_ctx_count++;
    s_thread_ctx[idx] = {};
    s_thread_ctx[idx].tid = tid;
    k_mutex_unlock(&s_ctx_mutex);
    return s_thread_ctx[idx];
}

// ---------------------------------------------------------------------------
// Shared buffers
// ---------------------------------------------------------------------------

static uint8_t s_buf[DXRT_PROFILING_BUFFER_SIZE];
static uint8_t s_tx_buf[DXRT_PROFILING_BUFFER_SIZE];
static uint32_t s_wp = 0;
#    ifdef DXRT_PROFILING_CTF
static uint8_t s_name_tx_buf[DXRT_PROFILING_MAX_SCOPES * sizeof(CtfNameRecord)];
#    endif
static atomic_t s_drop_count = ATOMIC_INIT(0);

K_MUTEX_DEFINE(s_buf_mutex);
K_SEM_DEFINE(s_drain_sem, 0, 1); // NOLINT(clang-diagnostic-c++98-compat-extra-semi)

// ---------------------------------------------------------------------------
// UART
// ---------------------------------------------------------------------------

static const struct device* s_uart_dev = nullptr;

#    define PROFILING_UART_TURN_ADDR 0x22A00180
static volatile uint32_t* s_uart_turn = nullptr;
static uint32_t s_core_id = 0;
#    ifndef DXRT_PROFILING_UART_NUM_PEERS
#        define DXRT_PROFILING_UART_NUM_PEERS 1
#    endif
static uint32_t s_num_hosts = 1;

#    define UART_CHUNK_BYTES 32

// Returns this core's contiguous 0-based rank among the UART-sharing peers.
// Computed at configure time from DXRT_PROFILING_PEERS by cmake/modules/profiling.cmake.
static uint32_t uart_rank()
{
#    ifdef DXRT_PROFILING_UART_PEER_RANK
    return DXRT_PROFILING_UART_PEER_RANK;
#    else
    return 0;
#    endif
}

static void uart_send(const uint8_t* data, size_t len)
{
    if (s_uart_dev == nullptr || len == 0) {
        return;
    }
    size_t sent = 0;
    while (sent < len) {
        size_t chunk = MIN(UART_CHUNK_BYTES, len - sent);
        for (size_t i = 0; i < chunk; ++i) {
            uart_poll_out(s_uart_dev, data[sent + i]);
        }
        sent += chunk;
        k_yield();
    }
}

static void emit_locked(const void* data, int len)
{
    if (len > 0 && s_wp + (uint32_t) len <= DXRT_PROFILING_BUFFER_SIZE) {
        memcpy(s_buf + s_wp, data, (uint32_t) len);
        s_wp += (uint32_t) len;
    }
}

static void write_record_locked(const char* name, uint32_t start_us, uint32_t duration_us)
{
// function for writing in the buffer
#    ifdef DXRT_PROFILING_CTF
    CtfRecord rec;
    rec.type = CTF_TYPE_TRACE;
    rec.id = get_or_register_id_locked(name);
    rec.timestamp_us = start_us;
    rec.duration_us = duration_us;
    if (rec.id != UINT8_MAX) {
        emit_locked(&rec, sizeof(rec));
    }
#    else
    char line[80];
    int len =
        snprintk(line, sizeof(line), "[TRACE] %s t=%u dur=%u us\n", name, start_us, duration_us);
    emit_locked(line, len);
#    endif
}

// thread data;
#    define MAX_THREAD_COLLECT 16

struct ThreadInfo
{
    char name[24];
    size_t free_bytes;
    size_t total_bytes;
};

struct ThreadCollector
{
    ThreadInfo entries[MAX_THREAD_COLLECT];
    int count = 0;
};

static ThreadCollector s_tc;

// callback required by zephyr
static void collect_thread_cb(const struct k_thread* t, void* user)
{
    auto* c = reinterpret_cast<ThreadCollector*>(user);
    if (c->count >= MAX_THREAD_COLLECT) {
        return;
    }
    auto& e = c->entries[c->count++];
    const char* n = k_thread_name_get(const_cast<struct k_thread*>(t));
    strncpy(e.name, n ? n : "?", sizeof(e.name) - 1);
    e.name[sizeof(e.name) - 1] = '\0';
    k_thread_stack_space_get(const_cast<struct k_thread*>(t), &e.free_bytes);
    e.total_bytes = t->stack_info.size;
}

// ---------------------------------------------------------------------------
// Drain thread
// ---------------------------------------------------------------------------

// Must be called with s_buf_mutex held.
static void write_heaps_locked(struct k_heap* heaps, int n_heaps, uint32_t ts_us)
{
    for (int i = 0; i < n_heaps; ++i) {
        struct sys_memory_stats stats;
        if (sys_heap_runtime_stats_get(&heaps[i].heap, &stats) != 0) {
            continue;
        }
#    ifdef DXRT_PROFILING_CTF
        char heap_name[CTF_NAME_LEN];
        snprintk(heap_name, sizeof(heap_name), "heap[%d]", i);
        CtfRecord rec;
        rec.type = CTF_TYPE_TRACE;
        rec.id = get_or_register_id_locked(heap_name);
        rec.timestamp_us = ts_us;
        rec.duration_us = (uint32_t) stats.allocated_bytes;
        if (rec.id != UINT8_MAX) {
            emit_locked(&rec, sizeof(rec));
        }
#    else
        char line[96];
        int len = snprintk(
            line,
            sizeof(line),
            "[SNAP] t=%ums heap[%d]: used=%zu free=%zu peak=%zu\n",
            ts_us,
            i,
            stats.allocated_bytes,
            stats.free_bytes,
            stats.max_allocated_bytes
        );
        emit_locked(line, len);
#    endif
    }
#    if defined(CONFIG_COMMON_LIBC_MALLOC) && defined(CONFIG_SYS_HEAP_RUNTIME_STATS)
    {
        struct sys_memory_stats stats;
        if (malloc_runtime_stats_get(&stats) == 0) {
#        ifdef DXRT_PROFILING_CTF
            CtfRecord rec;
            rec.type = CTF_TYPE_TRACE;
            rec.id = get_or_register_id_locked("heap[libc]");
            rec.timestamp_us = ts_us;
            rec.duration_us = (uint32_t) stats.allocated_bytes;
            if (rec.id != UINT8_MAX) {
                emit_locked(&rec, sizeof(rec));
            }
#        else
            char line[96];
            int len = snprintk(
                line,
                sizeof(line),
                "[SNAP] t=%ums heap[libc]: used=%zu free=%zu peak=%zu\n",
                ts_us,
                stats.allocated_bytes,
                stats.free_bytes,
                stats.max_allocated_bytes
            );
            emit_locked(line, len);
#        endif
        }
    }
#    endif
}

// Must be called with s_buf_mutex held.
static void write_snapshot_locked(struct k_heap* heaps, int n_heaps, uint32_t ts_us)
{
    write_heaps_locked(heaps, n_heaps, ts_us);

    for (int i = 0; i < s_tc.count; ++i) {
        const char* tname = s_tc.entries[i].name[0] != '\0' ? s_tc.entries[i].name : "?";
#    ifdef DXRT_PROFILING_CTF
        char stk_name[CTF_NAME_LEN];
        snprintk(stk_name, sizeof(stk_name), "stk:%s", tname);
        CtfRecord rec;
        rec.type = CTF_TYPE_TRACE;
        rec.id = get_or_register_id_locked(stk_name);
        rec.timestamp_us = ts_us;
        rec.duration_us = (uint32_t) (s_tc.entries[i].total_bytes - s_tc.entries[i].free_bytes);
        if (rec.id != UINT8_MAX) {
            emit_locked(&rec, sizeof(rec));
        }
#    else
        char line[80];
        int len = snprintk(
            line,
            sizeof(line),
            "[STACK] t=%ums %s: used=%zu free=%zu total=%zu\n",
            ts_us,
            tname,
            s_tc.entries[i].total_bytes - s_tc.entries[i].free_bytes,
            s_tc.entries[i].free_bytes,
            s_tc.entries[i].total_bytes
        );
        emit_locked(line, len);
#    endif
    }

#    ifndef DXRT_PROFILING_CTF
    {
        char line[64];
        int len = snprintk(
            line,
            sizeof(line),
            "[DROP] t=%uus dropped=%u\n",
            ts_us,
            (unsigned) atomic_get(&s_drop_count)
        );
        emit_locked(line, len);
    }
#    endif
}

static void drain_thread_fn(void*, void*, void*)
{
    DXRT_LOG_INF("[PROFILING] drain thread started");
    int64_t last_snapshot_ms = k_uptime_get();

    while (true) {
        k_sem_take(&s_drain_sem, K_MSEC(DXRT_PROFILING_SNAPSHOT_INTERVAL_MS));

        int64_t now_ms = k_uptime_get();
        bool do_snapshot = (now_ms - last_snapshot_ms >= DXRT_PROFILING_SNAPSHOT_INTERVAL_MS);

        uint32_t ts_us = 0;
        struct k_heap* heaps = nullptr;
        int n_heaps = 0;

        if (do_snapshot) {
            last_snapshot_ms = now_ms;
            ts_us = (uint32_t) k_cyc_to_us_floor64(k_cycle_get_32());
            n_heaps = k_heap_array_get(&heaps);
            s_tc.count = 0;
            k_thread_foreach(collect_thread_cb, &s_tc);
        }

        bool my_turn =
            (s_uart_turn == nullptr) || (*s_uart_turn % s_num_hosts == s_core_id % s_num_hosts);

        if (my_turn) {
            // Flush buffered trace data first so snapshot records land in an empty buffer
            k_mutex_lock(&s_buf_mutex, K_FOREVER);
#    ifdef DXRT_PROFILING_CTF
            uint32_t name_to_send = s_name_wp;
            if (name_to_send > 0) {
                memcpy(s_name_tx_buf, s_name_buf, name_to_send);
                s_name_wp = 0;
            }
#    endif
            uint32_t to_send = s_wp;
            if (to_send > 0) {
                memcpy(s_tx_buf, s_buf, to_send);
                s_wp = 0;
            }
            if (do_snapshot) {
                write_snapshot_locked(heaps, n_heaps, ts_us);
            }
            k_mutex_unlock(&s_buf_mutex);

#    ifdef DXRT_PROFILING_CTF
            if (name_to_send > 0) {
                uart_send(s_name_tx_buf, name_to_send);
            }
#    endif
            if (to_send > 0) {
                uart_send(s_tx_buf, to_send);
            }
            if (s_uart_turn != nullptr) {
                *s_uart_turn = *s_uart_turn + 1u;
            }
        } else if (do_snapshot) {
            // Not our turn — accumulate snapshot records for the next cycle.
            k_mutex_lock(&s_buf_mutex, K_FOREVER);
            write_snapshot_locked(heaps, n_heaps, ts_us);
            k_mutex_unlock(&s_buf_mutex);
        }
    }
}

K_THREAD_DEFINE( // NOLINT(clang-diagnostic-c++98-compat-extra-semi)
    dxrt_drain_thread,
    DRAIN_STACK_SIZE,
    drain_thread_fn,
    nullptr,
    nullptr,
    nullptr,
    DRAIN_PRIORITY,
    0,
    2000
);

// ---------------------------------------------------------------------------
// Public backend
// ---------------------------------------------------------------------------

namespace ADI::dxrt {

void profiling_init(uint32_t host_id)
{
    s_core_id = host_id;
    s_num_hosts = DXRT_PROFILING_UART_NUM_PEERS;
#    ifdef DXRT_PROFILING_CTF
    s_ctf_id_base = (uint8_t) (host_id * DXRT_PROFILING_MAX_SCOPES);
#    endif

    s_uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_tracing_uart));
    if (!device_is_ready(s_uart_dev)) {
        DXRT_LOG_ERR("[PROFILING] tracing UART not ready");
        s_uart_dev = nullptr;
        return;
    }
    DXRT_LOG_INF(
        "[PROFILING] init — mode: %s UART: %s host_id: %u ctf_id_base: %u",
#    ifdef DXRT_PROFILING_CTF
        "CTF",
#    else
        "plaintext",
#    endif
        s_uart_dev->name,
        host_id,
#    ifdef DXRT_PROFILING_CTF
        s_ctf_id_base
#    else
        0u
#    endif
    );


    if (s_num_hosts > 1) {
        s_core_id = uart_rank();
        s_uart_turn = (volatile uint32_t*) PROFILING_UART_TURN_ADDR;
        *s_uart_turn = 0;
        DXRT_LOG_INF(
            "[PROFILING] UART guard: turn-based @ 0x%08x (core %u, %u hosts)",
            PROFILING_UART_TURN_ADDR,
            s_core_id,
            s_num_hosts
        );
    }
}

uint32_t profiling_timestamp_us()
{
    return (uint32_t) k_cyc_to_us_floor64(k_cycle_get_32());
}

void profiling_segment_begin()
{
    ThreadCtx& ctx = get_thread_ctx();
    ctx.stage.count = 0;
#    if DXRT_PROFILING_SAMPLE_EVERY_N > 0
    ctx.sample_this_poll = (ctx.poll_count % DXRT_PROFILING_SAMPLE_EVERY_N == 0);
#    else
    ctx.sample_this_poll = false;
#    endif
    ctx.poll_count++;
}

void profiling_trace_end(const char* name, uint32_t start_us, uint32_t duration_us)
{
    ThreadCtx& ctx = get_thread_ctx();
    if (!ctx.sample_this_poll) {
        return;
    }
    if (ctx.stage.count < DXRT_PROFILING_MAX_SEGMENT_RECORDS) {
        ctx.stage.records[ctx.stage.count++] = {
            .name = name, .start_us = start_us, .duration_us = duration_us
        };
    }
}

void profiling_segment_commit()
{
    ThreadCtx& ctx = get_thread_ctx();
    if (ctx.stage.count == 0) {
        return;
    }

    if (k_mutex_lock(&s_buf_mutex, K_NO_WAIT) != 0) {
        atomic_inc(&s_drop_count);
        ctx.stage.count = 0;
        return;
    }

    uint32_t needed = 0;
#    ifdef DXRT_PROFILING_CTF
    needed += sizeof(CtfRecord) * ctx.stage.count;
#    else
    needed += 80 * ctx.stage.count;
#    endif

    if (s_wp + needed > DXRT_PROFILING_BUFFER_SIZE) {
        atomic_inc(&s_drop_count);
        k_mutex_unlock(&s_buf_mutex);
        ctx.stage.count = 0;
        return;
    }

    for (int i = 0; i < ctx.stage.count; ++i) {
        write_record_locked(
            ctx.stage.records[i].name,
            ctx.stage.records[i].start_us,
            ctx.stage.records[i].duration_us
        );
    }

    bool trigger = (s_wp >= DRAIN_THRESHOLD);
    k_mutex_unlock(&s_buf_mutex);

    if (trigger) {
        k_sem_give(&s_drain_sem);
    }

    ctx.stage.count = 0;
}

void profiling_mem_snapshot(const char* label)
{
    // called at configure time by main thread
    //
    struct k_heap* heaps = nullptr;
    int n = k_heap_array_get(&heaps);

    k_mutex_lock(&s_buf_mutex, K_FOREVER);
    write_heaps_locked(heaps, n, profiling_timestamp_us());
    k_mutex_unlock(&s_buf_mutex);
}

void profiling_stack_mark()
{
    // CONFIG_INIT_STACKS=y handles stack painting automatically on Zephyr.
}

} // namespace ADI::dxrt

#endif // DXRT_PROFILING_ENABLED
