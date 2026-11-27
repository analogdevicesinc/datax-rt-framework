/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"
#include "core/pipeline.hpp"

#if defined(__ZEPHYR__)
#    include "modules/zephyr/shm_link.hpp"
#else
#    include "modules/posix/shm_link.hpp"
#    include "modules/stream_link.hpp"
#endif

// Ensemble E8 with Linux on the A32, one chain over four hosts along the links: sine on the HE,
// a gain on the HP (the manager, with an IIO server on UART4), a gain on the A32 (Linux), the sink
// on a PC on the DevKit's MCU USB (J2). HE-HP and HP-A32 are shared memory, A32-PC is the USB
// serial gadget.
// All images build from this header; rebuild and flash them all after any change.

namespace ADI::dxrt {

enum E8LinuxChainHostId : HostId
{
    HostHp = 1,
    HostHe = 2,
    HostA32 = 3,
    HostPc = 4,
};

enum E8LinuxChainNodeId : NodeId
{
    NodeSineWave = 1,
    NodeGainHp = 2,
    NodeGainA32 = 3,
    NodeSink = 4,
    // The manager's tap node, not in any chain: libiio reads the tapped node's output from it
    NodeIioTap = 5,
};

inline const Pipeline PIPELINE{
    .name = "Linux Chain",
    .chains =
        {
            {
                .id = 1,
                .name = "Chain1",
                .nodes =
                    {
                        {.id = NodeSineWave,
                         .host = HostHe,
                         .parameters =
                             {
                                 {.name = "frequency", .value = "250"},
                                 {.name = "amplitude", .value = "0.8"},
                                 {.name = "sample_rate", .value = "8000"},
                                 {.name = "num_samples", .value = "256"},
                                 {.name = "num_channels", .value = "1"},
                             }},
                        {.id = NodeGainHp,
                         .host = HostHp,
                         .parameters = {{.name = "scale_linear", .value = "0.5"}}},
                        {.id = NodeGainA32,
                         .host = HostA32,
                         .parameters = {{.name = "scale_linear", .value = "0.5"}}},
                        {.id = NodeSink, .host = HostPc},
                    },
            },
        },
    .topology = {{HostHp, HostHe}, {HostHp, HostA32}, {HostA32, HostPc}},
    .manager_host = HostHp,
    .host_names = {{HostHp, "RTSS-HP"}, {HostHe, "RTSS-HE"}, {HostA32, "APSS"}, {HostPc, "PC"}},
};

// Linux boots seconds after the M55s and the PC program starts by hand: the links to the A32
// and the PC handshake, and wait for their peer however long it takes
inline constexpr uint32_t WAIT_FOREVER_MS = UINT32_MAX;

// The BASE kernel's USB serial gadget, second port (ttyGS0 has a getty, see dxrt.dtso). The baud
// rate means nothing over USB
inline constexpr const char* A32_USB_TTY = "/dev/ttyGS1";
inline constexpr uint32_t USB_BAUD = 115200;

// Rings in the dxrt-shm reserved-memory node of the Linux devicetree (dxrt.dtso). Per peer of the
// HP, in host order: HP->peer, then peer->HP.
inline constexpr uintptr_t SHM_RINGS_BASE = 0x027CD000U;
inline constexpr size_t SHM_RING_BYTES = 0x2000U;

/// The shared-memory link from `self` to `other`; one of the two is the HP. Its connect()
/// waits for the peer's ring: the HP's for the A32's, which the A32 sets up only once the PC is
/// connected. On the A32 it fails if the rings can't be mapped.
inline atl::RcPtr<ShmLink> make_shm_link(HostId self, HostId other)
{
    const bool hp = self == HostHp;
    const HostId peer = hp ? other : self;
    const uintptr_t hp_to_peer = SHM_RINGS_BASE + 2 * SHM_RING_BYTES * (peer == HostHe ? 0 : 1);
    const uintptr_t peer_to_hp = hp_to_peer + SHM_RING_BYTES;
    return atl::make_rc<ShmLink>(
        self,
        PIPELINE.manager_host,
        hp ? hp_to_peer : peer_to_hp,
        hp ? peer_to_hp : hp_to_peer,
        SHM_RING_BYTES
    );
}

} // namespace ADI::dxrt
