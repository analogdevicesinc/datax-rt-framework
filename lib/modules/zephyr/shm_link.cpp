/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/shm_link.hpp"

#include <zephyr/cache.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/barrier.h>

#include "core/logging.hpp"
#include "core/message_codec.hpp"

// spsc_pbuf.h's MAX() expands to identical branches when the local and remote lines match
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic push
#    pragma GCC diagnostic ignored "-Wduplicated-branches"
#endif
#include <zephyr/sys/spsc_pbuf.h>

namespace {

// The cache line spsc_pbuf lays the ring out for
constexpr size_t SPSC_LINE = Z_SPSC_PBUF_DCACHE_LINE; // NOLINT(bugprone-branch-clone)
#if defined(__GNUC__) && !defined(__clang__)
#    pragma GCC diagnostic pop
#endif

// Ring alignment and size granule: spsc_pbuf's cache line, or a word without one
constexpr size_t RING_ALIGN = (SPSC_LINE > sizeof(uint32_t)) ? SPSC_LINE : sizeof(uint32_t);
constexpr size_t MIN_RING_BYTES = 256;
// spsc_pbuf_free() keeps the read index in 16 bits
constexpr size_t MAX_RING_BYTES = 64 * 1024;

// The message_codec type, then 3 reserved bytes: the payload starts 4-byte aligned, like the
// packet, so a Data block lands aligned too
constexpr size_t PACKET_HEADER = 4;

} // namespace

DXRT_LOG_MODULE_REGISTER(shm_link, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

ShmLink::ShmLink(
    HostId host_id,
    HostId manager_host,
    uintptr_t tx_address,
    uintptr_t rx_address,
    size_t bytes
) :
    m_host_id(host_id),
    m_manager_host(manager_host),
    m_tx_address(tx_address),
    m_rx_address(rx_address),
    m_bytes(bytes)
{
}

HostId ShmLink::get_host_id() const
{
    return m_host_id;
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

    if (m_tx_address % RING_ALIGN != 0 || m_rx_address % RING_ALIGN != 0
        || m_bytes % RING_ALIGN != 0 || m_bytes < MIN_RING_BYTES || m_bytes > MAX_RING_BYTES) {
        DXRT_LOG_ERR(
            "ShmLink: rings at 0x%lx/0x%lx of %zu B: need %zu-byte alignment, %zu to %zu B",
            static_cast<unsigned long>(m_tx_address),
            static_cast<unsigned long>(m_rx_address),
            m_bytes,
            RING_ALIGN,
            MIN_RING_BYTES,
            MAX_RING_BYTES
        );
        return false;
    }

    m_tx = spsc_pbuf_init(reinterpret_cast<void*>(m_tx_address), m_bytes, SPSC_PBUF_CACHE);
    // A larger packet can wait forever: on an empty ring whose indices sit near the middle, it
    // fits neither before the end nor, once the wrap padding is in, before the indices
    m_max_packet = m_tx->common.len / 2 - 2 * sizeof(uint32_t);

    if (m_connect_timeout_ms == 0 || rx_ready()) {
        return true;
    }
    DXRT_LOG_INF("ShmLink: waiting for peer %u to initialise its ring", m_peer.get_or(0));
    const int64_t waiting_since = k_uptime_get();
    while (!rx_ready()) {
        if (m_connect_timeout_ms != WAIT_FOREVER
            && k_uptime_get() - waiting_since >= m_connect_timeout_ms) {
            DXRT_LOG_ERR("ShmLink: peer %u didn't initialise its ring", m_peer.get_or(0));
            return false;
        }
        k_msleep(1);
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

    const int64_t stalled_since = k_uptime_get();
    while (true) {
        {
            auto guard = m_tx_mutex.lock();
            char* packet = nullptr;
            if (spsc_pbuf_alloc(m_tx, static_cast<uint16_t>(len), &packet)
                >= static_cast<int>(len)) {
                auto* dst = reinterpret_cast<uint8_t*>(packet);
                dst[0] = static_cast<uint8_t>(message_codec::type_of(msg));
                dst[1] = dst[2] = dst[3] = 0;
                const size_t written =
                    PACKET_HEADER + message_codec::serialize(msg, dst + PACKET_HEADER);
                spsc_pbuf_commit(m_tx, static_cast<uint16_t>(written));
                return true;
            }
        }
        if (k_uptime_get() - stalled_since >= m_write_timeout_ms) {
            DXRT_LOG_WRN("ShmLink: ring to peer %u full, dropping a message", m_peer.get_or(0));
            return false;
        }
        // The peer may be waiting on its own full ring for us to drain it: on a cooperative
        // executor, this thread is the one that polls. Outside the TX lock, so a listener
        // that sends doesn't deadlock.
        poll();
        k_msleep(1);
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
    if (m_rx != nullptr) {
        return true;
    }
    if (m_tx == nullptr) {
        return false;
    }
    // spsc_pbuf reads `len` and `flags` as immutable: fetch the peer's init once before using
    // the ring. Both rings have the same size, so an initialised one has our `len`.
    auto* rx = reinterpret_cast<spsc_pbuf*>(m_rx_address);
    sys_cache_data_invd_range(&rx->common, sizeof(rx->common));
    barrier_dmem_fence_full();
    if (rx->common.len != m_tx->common.len || (rx->common.flags & SPSC_PBUF_CACHE) == 0) {
        // A peer storing `len` and `flags` one at a time shows them apart for a moment
        if (rx->common.len != 0 && rx->common.flags != 0 && !m_warned_layout) {
            m_warned_layout = true;
            DXRT_LOG_ERR(
                "ShmLink: peer's ring has len %u flags 0x%x, want len %u with SPSC_PBUF_CACHE",
                rx->common.len,
                rx->common.flags,
                m_tx->common.len
            );
        }
        return false;
    }
    m_rx = rx;
    return true;
}

void ShmLink::poll() const
{
    if (m_rx_active.test_and_set(MemoryOrder::Acquire)) {
        return;
    }

    if (rx_ready()) {
        char* packet = nullptr;
        uint16_t len;
        while ((len = spsc_pbuf_claim(m_rx, &packet)) > 0) {
            // Listeners copy what they keep before returning, so decode in place
            const auto* bytes = reinterpret_cast<const uint8_t*>(packet);
            if (len >= PACKET_HEADER) {
                message_codec::dispatch(
                    bytes[0],
                    bytes + PACKET_HEADER,
                    len - PACKET_HEADER,
                    m_host_listener,
                    m_pipeline_listener
                );
            }
            spsc_pbuf_free(m_rx, len);
        }
    }

    m_rx_active.clear(MemoryOrder::Release);
}

} // namespace ADI::dxrt
