/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atl/option.hpp"
#include "core/atomic.hpp"
#include "core/message_link.hpp"
#include "core/mutex.hpp"

namespace ADI::dxrt {

/// MessageLink from Linux userspace to a Zephyr core's ShmLink (modules/zephyr/shm_link.hpp)
/// over shared memory. Same rings and packets: a Zephyr spsc_pbuf per direction, flagged
/// SPSC_PBUF_CACHE and laid out for a RING_LINE-byte cache line, which this re-implements.
///
/// The rings are physical memory mapped through /dev/mem with O_SYNC, which ARM Linux maps
/// Normal non-cacheable for memory it knows (a reserved-memory node): no cache maintenance on
/// this side, only full-system barriers. Without O_SYNC the mapping would be cacheable and not
/// coherent with the other core.
///
/// Each side initialises the ring it writes in connect() and, unless told otherwise
/// (set_connect_timeout()), waits there until its peer has initialised the other. Both start on
/// rings zeroed in memory. A packet larger than half the ring's data area less 8 bytes is
/// refused. A send waits while the ring is full, draining the other ring meanwhile, and fails,
/// dropping the whole message, if it still doesn't fit after the write timeout.
class ShmLink final : public MessageLink
{
public:
    static constexpr uint32_t DEFAULT_WRITE_TIMEOUT_MS = 1000;
    static constexpr uint32_t WAIT_FOREVER = UINT32_MAX;

    /// The cache line the rings are laid out for: the larger of the Zephyr peer's
    /// CONFIG_DCACHE_LINE_SIZE and CONFIG_SPSC_PBUF_REMOTE_DCACHE_LINE
    static constexpr size_t RING_LINE = 32;

    /// The ring this host writes and the one it reads, `bytes` each: 256 B to 64 KiB, a
    /// multiple of RING_LINE and aligned to it. The peer passes them swapped. They are
    /// physical addresses in `mem_path`, or, with a null `mem_path`, this process's own
    /// memory (tests).
    ShmLink(
        HostId host_id,
        HostId manager_host,
        uintptr_t tx_address,
        uintptr_t rx_address,
        size_t bytes,
        const char* mem_path = "/dev/mem"
    );
    ~ShmLink() override;

    ShmLink(const ShmLink&) = delete;
    ShmLink& operator=(const ShmLink&) = delete;
    ShmLink(ShmLink&&) = delete;
    ShmLink& operator=(ShmLink&&) = delete;

    [[nodiscard]] HostId get_host_id() const override;

    /// Fails if the rings are misplaced or can't be mapped.
    bool connect(atl::Span<const HostId> hosts_to_connect) override;

    /// How long a send waits for room in a full ring before dropping the message. Set before
    /// connect().
    void set_write_timeout(uint32_t timeout_ms);

    /// How long connect() waits for the peer to initialise its ring, failing if it hasn't by
    /// then: WAIT_FOREVER (the default) or a timeout; 0 doesn't wait. Set before connect().
    void set_connect_timeout(uint32_t timeout_ms);

    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const ControlMessage& msg) const override;
    bool send(const DataMessage& msg) const override;
    bool send(const NodeInfoMessage& msg) const override;
    bool send(const SetParamMessage& msg) const override;
    bool send(const TapMessage& msg) const override;
    // NOLINTEND(modernize-use-nodiscard)

    void set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline) override;
    void poll() const override;

private:
    struct Mapping
    {
        uint8_t* ring = nullptr;
        void* base = nullptr; // page-aligned, for munmap(); null for our own memory
        size_t bytes = 0;
    };

    template<typename Msg>
    bool send_message(const Msg& msg) const;
    template<Routable M>
    bool send_unicast(const M& msg) const;

    [[nodiscard]] bool map(int fd, uintptr_t address, Mapping& mapping) const;
    static void unmap(Mapping& mapping);
    [[nodiscard]] bool rx_ready() const;

    HostId m_host_id;
    HostId m_manager_host;
    atl::Option<HostId> m_peer{};

    uintptr_t m_tx_address;
    uintptr_t m_rx_address;
    size_t m_bytes;
    const char* m_mem_path;
    uint32_t m_write_timeout_ms = DEFAULT_WRITE_TIMEOUT_MS;
    uint32_t m_connect_timeout_ms = WAIT_FOREVER;

    Mapping m_tx; // set by connect()
    Mapping m_rx;
    uint32_t m_len = 0; // the data area of both rings; 0 until connect() succeeds
    size_t m_max_packet = 0;

    // poll() only
    mutable bool m_rx_up = false; // the peer has initialised its ring
    mutable bool m_warned_layout = false;

    HostMessageHandler* m_host_listener = nullptr;
    PipelineMessageHandler* m_pipeline_listener = nullptr;

    // A ring allows one writer and one reader at a time
    mutable Mutex<void> m_tx_mutex;
    AtomicFlag m_rx_active;
};

} // namespace ADI::dxrt
