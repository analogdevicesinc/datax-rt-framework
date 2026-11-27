/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/posix/shm_link.hpp"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#include "atl/algorithm.hpp"
#include "core/logging.hpp"
#include "core/message_codec.hpp"
#include "core/thread.hpp"

DXRT_LOG_MODULE_REGISTER(shm_link, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    // The ring is a Zephyr spsc_pbuf with SPSC_PBUF_CACHE (zephyr/lib/os/spsc_pbuf.c): `len`,
    // `flags`, `rd_idx`, then `wr_idx` on the next cache line, the data right after it. The
    // indices are offsets into the data; only the writer stores `wr_idx`, only the reader
    // `rd_idx`.
    constexpr size_t LEN_OFFSET = 0;
    constexpr size_t FLAGS_OFFSET = 4;
    constexpr size_t RD_OFFSET = 8;
    constexpr size_t WR_OFFSET = (ShmLink::RING_LINE > 12) ? ShmLink::RING_LINE : 12;
    constexpr size_t DATA_OFFSET = WR_OFFSET + sizeof(uint32_t);
    constexpr uint32_t SPSC_PBUF_CACHE = 1U << 0U;

    // Each packet starts with its length (big-endian, in the first 2 of 4 bytes) and is
    // padded to a word. A 0xFF where a packet would start sends the reader back to offset 0.
    constexpr uint32_t LEN_SZ = sizeof(uint32_t);
    constexpr uint8_t PADDING_MARK = 0xFF;
    // Left free so that a full ring doesn't look empty
    constexpr uint32_t FREE_SPACE_DISTANCE = sizeof(uint32_t);

    constexpr size_t MIN_RING_BYTES = 256;
    // spsc_pbuf_free() keeps the read index in 16 bits
    constexpr size_t MAX_RING_BYTES = size_t{64} * 1024;

    // The message_codec type, then 3 reserved bytes: the payload starts 4-byte aligned, like
    // the packet, so a Data block lands aligned too
    constexpr size_t PACKET_HEADER = 4;

    // Orders this side's ring accesses for the other core too. The peer is outside the A32's
    // inner-shareable domain, so a full-system barrier, not the dmb ish of a thread fence
    void fence()
    {
#if defined(__arm__) || defined(__aarch64__)
        asm volatile("dmb sy" ::: "memory");
#else
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    }

    uint64_t now_ms()
    {
        struct timespec ts{};
        clock_gettime(CLOCK_MONOTONIC, &ts);
        return (static_cast<uint64_t>(ts.tv_sec) * 1000U)
            + (static_cast<uint64_t>(ts.tv_nsec) / 1000000U);
    }

    // The other core writes the words and bytes we poll, so every access is a single load or
    // store the compiler can't merge, tear or hoist out of a loop
    uint32_t load(const uint8_t* ring, size_t offset)
    {
        return __atomic_load_n(reinterpret_cast<const uint32_t*>(ring + offset), __ATOMIC_RELAXED);
    }

    void store(uint8_t* ring, size_t offset, uint32_t value)
    {
        __atomic_store_n(reinterpret_cast<uint32_t*>(ring + offset), value, __ATOMIC_RELAXED);
    }

    uint8_t load_byte(const uint8_t* data, uint32_t idx)
    {
        return __atomic_load_n(data + idx, __ATOMIC_RELAXED);
    }

    void store_byte(uint8_t* data, uint32_t idx, uint8_t value)
    {
        __atomic_store_n(data + idx, value, __ATOMIC_RELAXED);
    }

    uint32_t round_up_to_word(uint32_t idx)
    {
        return (idx + 3U) & ~3U;
    }

    void ring_init(uint8_t* ring, uint32_t len)
    {
        // The peer attaches once `len` and `flags` match: hide the ring before resetting it,
        // and publish it last
        store(ring, LEN_OFFSET, 0);
        fence();
        store(ring, RD_OFFSET, 0);
        store(ring, WR_OFFSET, 0);
        fence();
        store(ring, FLAGS_OFFSET, SPSC_PBUF_CACHE);
        store(ring, LEN_OFFSET, len);
        fence();
    }

    // spsc_pbuf_alloc(): room for `len` bytes at the write index, wrapping to the start if it
    // only fits there. Returns how many bytes fit (maybe fewer than `len`), at `*idx`.
    uint32_t ring_alloc(uint8_t* ring, uint32_t len, uint32_t* idx)
    {
        const auto pblen = static_cast<int32_t>(load(ring, LEN_OFFSET));
        uint8_t* data = ring + DATA_OFFSET;
        const auto space = static_cast<int32_t>(len + LEN_SZ);

        const auto rd_idx = static_cast<int32_t>(load(ring, RD_OFFSET));
        fence(); // the peer's reads of the freed space before our writes to it
        auto wr_idx = static_cast<int32_t>(load(ring, WR_OFFSET));
        int32_t free_space = 0;

        if (wr_idx >= rd_idx) {
            const int32_t remaining = pblen - wr_idx;
            if (remaining >= space || rd_idx <= space) {
                // At the end. With the reader at the start, the last word stays free.
                free_space =
                    remaining - ((rd_idx > 0) ? 0 : static_cast<int32_t>(FREE_SPACE_DISTANCE));
            } else {
                store_byte(data, static_cast<uint32_t>(wr_idx), PADDING_MARK);
                fence();
                wr_idx = 0;
                store(ring, WR_OFFSET, 0);
                free_space = rd_idx - static_cast<int32_t>(FREE_SPACE_DISTANCE);
            }
        } else {
            free_space = rd_idx - wr_idx - static_cast<int32_t>(FREE_SPACE_DISTANCE);
        }

        const int32_t fits = free_space - static_cast<int32_t>(LEN_SZ);
        *idx = static_cast<uint32_t>(wr_idx) + LEN_SZ;
        return fits <= 0 ? 0 : atl::min(len, static_cast<uint32_t>(fits));
    }

    // spsc_pbuf_commit(): publish the `len` bytes written after ring_alloc()
    void ring_commit(uint8_t* ring, uint32_t len)
    {
        const uint32_t pblen = load(ring, LEN_OFFSET);
        uint8_t* data = ring + DATA_OFFSET;
        uint32_t wr_idx = load(ring, WR_OFFSET);

        store_byte(data, wr_idx, static_cast<uint8_t>(len >> 8U));
        store_byte(data, wr_idx + 1, static_cast<uint8_t>(len));
        fence(); // the packet before the index that publishes it

        wr_idx = round_up_to_word(wr_idx + len + LEN_SZ);
        store(ring, WR_OFFSET, wr_idx == pblen ? 0 : wr_idx);
        fence();
    }

    // spsc_pbuf_claim(): the next packet's length, its data at `*idx`; 0 if there is none
    uint32_t ring_claim(uint8_t* ring, uint32_t* idx)
    {
        uint8_t* data = ring + DATA_OFFSET;
        const uint32_t wr_idx = load(ring, WR_OFFSET);
        fence(); // the index before the data it publishes
        uint32_t rd_idx = load(ring, RD_OFFSET);

        if (rd_idx == wr_idx) {
            return 0;
        }

        if (load_byte(data, rd_idx) == PADDING_MARK) {
            // The writer pads in two steps (mark, then the index): with the index not moved
            // yet, nothing follows the mark
            if (rd_idx == load(ring, WR_OFFSET)) {
                return 0;
            }
            rd_idx = 0;
            fence();
            store(ring, RD_OFFSET, 0);
            fence();
            if (rd_idx == wr_idx) {
                return 0;
            }
        }

        *idx = rd_idx + LEN_SZ;
        return (static_cast<uint32_t>(load_byte(data, rd_idx)) << 8U) | load_byte(data, rd_idx + 1);
    }

    // spsc_pbuf_free(): release the claimed `len`-byte packet
    void ring_free(uint8_t* ring, uint32_t len)
    {
        const uint32_t pblen = load(ring, LEN_OFFSET);
        const uint8_t* data = ring + DATA_OFFSET;
        uint32_t rd_idx = round_up_to_word(load(ring, RD_OFFSET) + len + LEN_SZ);

        if (rd_idx == pblen) {
            rd_idx = 0;
        } else if (load_byte(data, rd_idx) == PADDING_MARK) {
            // Unless the writer is still between the mark and the index
            if (rd_idx != load(ring, WR_OFFSET)) {
                rd_idx = 0;
            }
        }

        fence(); // our reads of the packet before the index that frees it
        store(ring, RD_OFFSET, rd_idx);
        fence();
    }

} // namespace

ShmLink::ShmLink(
    HostId host_id,
    HostId manager_host,
    uintptr_t tx_address,
    uintptr_t rx_address,
    size_t bytes,
    const char* mem_path
) :
    m_host_id(host_id),
    m_manager_host(manager_host),
    m_tx_address(tx_address),
    m_rx_address(rx_address),
    m_bytes(bytes),
    m_mem_path(mem_path)
{
}

ShmLink::~ShmLink()
{
    unmap(m_tx);
    unmap(m_rx);
}

HostId ShmLink::get_host_id() const
{
    return m_host_id;
}

bool ShmLink::map(int fd, uintptr_t address, Mapping& mapping) const
{
    if (fd < 0) {
        mapping.ring = reinterpret_cast<uint8_t*>(address);
        return true;
    }

    const auto page = static_cast<uintptr_t>(sysconf(_SC_PAGESIZE));
    const uintptr_t base = address & ~(page - 1);
    const size_t bytes = (address - base) + m_bytes;
    void* mapped =
        mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, static_cast<off_t>(base));
    if (mapped == MAP_FAILED) {
        DXRT_LOG_ERR(
            "ShmLink: mmap of 0x%lx failed: %s",
            static_cast<unsigned long>(address),
            strerror(errno)
        );
        return false;
    }
    mapping = Mapping{
        .ring = static_cast<uint8_t*>(mapped) + (address - base),
        .base = mapped,
        .bytes = bytes,
    };
    return true;
}

void ShmLink::unmap(Mapping& mapping)
{
    if (mapping.base != nullptr) {
        munmap(mapping.base, mapping.bytes);
    }
    mapping = Mapping{};
}

bool ShmLink::connect(atl::Span<const HostId> hosts_to_connect)
{
    for (auto host : hosts_to_connect) {
        if (host != m_host_id) {
            if (m_peer.is_some()) {
                DXRT_LOG_WRN("ShmLink: multiple remote hosts specified, using first");
                break;
            }
            m_peer = atl::Some(host);
        }
    }

    if (m_tx_address % RING_LINE != 0 || m_rx_address % RING_LINE != 0 || m_bytes % RING_LINE != 0
        || m_bytes < MIN_RING_BYTES || m_bytes > MAX_RING_BYTES) {
        DXRT_LOG_ERR(
            "ShmLink: rings at 0x%lx/0x%lx of %zu B: need %zu-byte alignment, %zu to %zu B",
            static_cast<unsigned long>(m_tx_address),
            static_cast<unsigned long>(m_rx_address),
            m_bytes,
            RING_LINE,
            MIN_RING_BYTES,
            MAX_RING_BYTES
        );
        return false;
    }

    int fd = -1;
    if (m_mem_path != nullptr) {
        fd = open(m_mem_path, O_RDWR | O_SYNC);
        if (fd < 0) {
            DXRT_LOG_ERR("ShmLink: failed to open %s: %s", m_mem_path, strerror(errno));
            return false;
        }
    }
    const bool mapped = map(fd, m_tx_address, m_tx) && map(fd, m_rx_address, m_rx);
    if (fd >= 0) {
        close(fd); // the mappings keep their own reference
    }
    if (!mapped) {
        unmap(m_tx);
        unmap(m_rx);
        return false;
    }

    m_len = static_cast<uint32_t>(m_bytes - DATA_OFFSET);
    ring_init(m_tx.ring, m_len);
    // A larger packet can wait forever: on an empty ring whose indices sit near the middle, it
    // fits neither before the end nor, once the wrap padding is in, before the indices
    m_max_packet = (m_len / 2) - (2 * sizeof(uint32_t));

    if (m_connect_timeout_ms == 0 || rx_ready()) {
        return true;
    }
    DXRT_LOG_INF("ShmLink: waiting for peer %u to initialise its ring", m_peer.get_or(0));
    const uint64_t waiting_since = now_ms();
    while (!rx_ready()) {
        if (m_connect_timeout_ms != WAIT_FOREVER
            && now_ms() - waiting_since >= m_connect_timeout_ms) {
            DXRT_LOG_ERR("ShmLink: peer %u didn't initialise its ring", m_peer.get_or(0));
            return false;
        }
        Thread::sleep_ms(1);
    }
    return true;
}

void ShmLink::set_write_timeout(uint32_t timeout_ms)
{
    m_write_timeout_ms = timeout_ms;
}

void ShmLink::set_connect_timeout(uint32_t timeout_ms)
{
    m_connect_timeout_ms = timeout_ms;
}

void ShmLink::set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline)
{
    m_host_listener = host;
    m_pipeline_listener = pipeline;
}

// =============================================================================
// TX
// =============================================================================

template<typename Msg>
bool ShmLink::send_message(const Msg& msg) const
{
    // m_max_packet stays 0 until connect() succeeds
    const size_t len = PACKET_HEADER + message_codec::max_size(msg);
    if (len > m_max_packet) {
        DXRT_LOG_ERR("ShmLink: %zu-byte message exceeds %zu bytes", len, m_max_packet);
        return false;
    }

    const uint64_t stalled_since = now_ms();
    while (true) {
        {
            auto guard = m_tx_mutex.lock();
            uint32_t idx = 0;
            if (ring_alloc(m_tx.ring, static_cast<uint32_t>(len), &idx) >= len) {
                uint8_t* dst = m_tx.ring + DATA_OFFSET + idx;
                dst[0] = static_cast<uint8_t>(message_codec::type_of(msg));
                dst[1] = dst[2] = dst[3] = 0;
                const size_t written =
                    PACKET_HEADER + message_codec::serialize(msg, dst + PACKET_HEADER);
                ring_commit(m_tx.ring, static_cast<uint32_t>(written));
                return true;
            }
        }
        if (now_ms() - stalled_since >= m_write_timeout_ms) {
            DXRT_LOG_WRN("ShmLink: ring to peer %u full, dropping a message", m_peer.get_or(0));
            return false;
        }
        // The peer may be waiting on its own full ring for us to drain it. Outside the TX
        // lock, so a listener that sends doesn't deadlock.
        poll();
        Thread::sleep_ms(1);
    }
}

template<Routable M>
bool ShmLink::send_unicast(const M& msg) const
{
    if (msg.dest_host == m_host_id) {
        if (m_host_listener) {
            detail::deliver_local(m_host_listener, msg);
        }
        return true;
    }
    return m_peer.is_some() && send_message(msg);
}

bool ShmLink::send(const ControlMessage& msg) const
{
    if (msg.dest_host.is_none() || msg.dest_host.get_unsafe() == m_host_id) {
        if (m_host_listener) {
            m_host_listener->on_control_message(msg);
        }
        if (msg.dest_host.is_some() || m_peer.is_none()) {
            return true;
        }
    }

    if (m_peer.is_none()) {
        DXRT_LOG_WRN("ShmLink: no peer connected, cannot send control");
        return false;
    }

    return send_message(msg);
}

bool ShmLink::send(const DataMessage& msg) const
{
    return send_unicast(msg);
}

bool ShmLink::send(const NodeInfoMessage& msg) const
{
    if (m_pipeline_listener && m_host_id == m_manager_host) {
        m_pipeline_listener->on_node_info(msg);
        return true;
    }

    if (m_peer.is_none()) {
        return true;
    }

    return send_message(msg);
}

bool ShmLink::send(const SetParamMessage& msg) const
{
    return send_unicast(msg);
}

bool ShmLink::send(const TapMessage& msg) const
{
    return send_unicast(msg);
}

// =============================================================================
// RX
// =============================================================================

bool ShmLink::rx_ready() const
{
    if (m_rx_up) {
        return true;
    }
    if (m_len == 0) {
        return false;
    }
    // Both rings have the same size, so an initialised one has our `len`
    const uint32_t len = load(m_rx.ring, LEN_OFFSET);
    const uint32_t flags = load(m_rx.ring, FLAGS_OFFSET);
    fence();
    if (len != m_len || (flags & SPSC_PBUF_CACHE) == 0) {
        // A peer storing `len` and `flags` one at a time shows them apart for a moment
        if (len != 0 && flags != 0 && !m_warned_layout) {
            m_warned_layout = true;
            DXRT_LOG_ERR(
                "ShmLink: peer's ring has len %u flags 0x%x, want len %u with SPSC_PBUF_CACHE",
                len,
                flags,
                m_len
            );
        }
        return false;
    }
    m_rx_up = true;
    return true;
}

void ShmLink::poll() const
{
    if (m_rx_active.test_and_set(MemoryOrder::Acquire)) {
        return;
    }

    if (rx_ready()) {
        uint32_t idx = 0;
        uint32_t len = 0;
        while ((len = ring_claim(m_rx.ring, &idx)) > 0) {
            // Listeners copy what they keep before returning, so decode in place
            const uint8_t* bytes = m_rx.ring + DATA_OFFSET + idx;
            if (len >= PACKET_HEADER) {
                message_codec::dispatch(
                    bytes[0],
                    bytes + PACKET_HEADER,
                    len - PACKET_HEADER,
                    m_host_listener,
                    m_pipeline_listener
                );
            }
            ring_free(m_rx.ring, len);
        }
    }

    m_rx_active.clear(MemoryOrder::Release);
}

} // namespace ADI::dxrt
