/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"
#include "core/pipeline.hpp"
#include "modules/zephyr/shm_link.hpp"

// Ensemble E8: the sine runs on the HE, the gain and the sink on the HP (the manager, with an IIO
// server on UART4).
// Both images build from this header; rebuild and flash both after any change.

namespace ADI::dxrt {

enum EnsembleHostId : HostId
{
    HostHp = 1,
    HostHe = 2,
};

enum EnsembleNodeId : NodeId
{
    NodeSineWave = 1,
    NodeGain = 2,
    NodeSink = 3,
    // The manager's tap node, not in any chain: libiio reads the tapped node's output from it
    NodeIioTap = 4,
};

inline const Pipeline PIPELINE{
    .name = "M55 Chain",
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
                        {.id = NodeGain,
                         .host = HostHp,
                         .parameters =
                             {
                                 {.name = "scale_linear", .value = "0.5"},
                             }},
                        {.id = NodeSink, .host = HostHp},
                    },
            },
        },
    .topology = {{HostHp, HostHe}},
    .manager_host = HostHp,
    .host_names = {{HostHp, "RTSS-HP"}, {HostHe, "RTSS-HE"}},
};

// The rings in global SRAM0, clear of the A32 stub at its start: HP->HE, then HE->HP
inline constexpr uintptr_t SHM_RINGS_BASE = 0x02200000U;
inline constexpr size_t SHM_RING_BYTES = 0x2000U;

/// The HP-HE link, from `self`'s end.
inline atl::RcPtr<ShmLink> make_link(HostId self)
{
    const uintptr_t hp_to_he = SHM_RINGS_BASE;
    const uintptr_t he_to_hp = SHM_RINGS_BASE + SHM_RING_BYTES;
    const bool hp = self == HostHp;
    return atl::make_rc<ShmLink>(
        self,
        PIPELINE.manager_host,
        hp ? hp_to_he : he_to_hp,
        hp ? he_to_hp : hp_to_he,
        SHM_RING_BYTES
    );
}

} // namespace ADI::dxrt
