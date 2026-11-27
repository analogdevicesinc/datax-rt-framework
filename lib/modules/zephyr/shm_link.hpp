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

struct spsc_pbuf;

namespace ADI::dxrt {

/// MessageLink to one peer core over shared memory: a Zephyr spsc_pbuf per direction, one
/// packet per message: the message_codec type, 3 reserved bytes (so a Data block stays 4-byte
/// aligned), then the message_codec payload.
///
/// Each core initialises the ring it writes in connect() and, unless told otherwise
/// (set_connect_timeout()), waits there until its peer has initialised the other. Both cores
/// start on rings zeroed in memory (not only in a core's cache). A packet larger than half the
/// ring's data area less 8 bytes is refused. A send waits while the ring is full, draining the
/// other ring meanwhile, and fails, dropping the whole message, if it still doesn't fit after
/// the write timeout.
///
/// Requires CONFIG_SPSC_PBUF=y. Rings in cacheable memory also need CONFIG_CACHE_MANAGEMENT=y
/// and spsc_pbuf's cache handling (not CONFIG_SPSC_PBUF_CACHE_NEVER).
class ShmLink final : public MessageLink
{
public:
    static constexpr uint32_t DEFAULT_WRITE_TIMEOUT_MS = 1000;
    static constexpr uint32_t WAIT_FOREVER = UINT32_MAX;

    /// The ring this core writes and the one it reads, `bytes` each: 256 B to 64 KiB, a
    /// multiple of the spsc_pbuf cache line and aligned to it. The peer passes them swapped.
    ShmLink(
        HostId host_id,
        HostId manager_host,
        uintptr_t tx_address,
        uintptr_t rx_address,
        size_t bytes
    );

    [[nodiscard]] HostId get_host_id() const override;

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
    template<typename Msg>
    bool send_message(const Msg& msg) const;
    template<Routable M>
    bool send_unicast(const M& msg) const;

    [[nodiscard]] bool rx_ready() const;

    HostId m_host_id;
    HostId m_manager_host;
    atl::Option<HostId> m_peer{};

    uintptr_t m_tx_address;
    uintptr_t m_rx_address;
    size_t m_bytes;
    uint32_t m_write_timeout_ms = DEFAULT_WRITE_TIMEOUT_MS;
    uint32_t m_connect_timeout_ms = WAIT_FOREVER;

    spsc_pbuf* m_tx = nullptr; // set by connect()
    size_t m_max_packet = 0;

    // poll() only
    mutable spsc_pbuf* m_rx = nullptr; // set once the peer has initialised it
    mutable bool m_warned_layout = false;

    HostMessageHandler* m_host_listener = nullptr;
    PipelineMessageHandler* m_pipeline_listener = nullptr;

    // spsc_pbuf allows one writer and one reader at a time
    mutable Mutex<void> m_tx_mutex;
    AtomicFlag m_rx_active;
};

} // namespace ADI::dxrt
