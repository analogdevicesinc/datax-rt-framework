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

// E8 voice demo: the HP's microphone feeds a speech gate (MicroNet-S) on the HE's NPU. While it
// hears speech, the HP taps the microphone into the keyword spotter (MicroNet-M) on its own NPU.
// Both images build from this header; rebuild and flash both after any change.

namespace ADI::dxrt {

enum EnsembleHostId : HostId
{
    HostHp = 1,
    HostHe = 2,
};

enum MicVadKwsNodeId : NodeId
{
    NodeMic = 1,
    NodeVad = 2,
    NodeVadControl = 3,
    // The tap node, not in a chain
    NodeKws = 4,
};

constexpr ChainId VAD_CHAIN_ID = 0;

// The models' file names and tensor quantisation. Both take the same MFCC input
constexpr const char* VAD_MODEL = "kws_micronet_s";
constexpr const char* VAD_OUTPUT_SCALE = "0.06285591";
constexpr const char* KWS_MODEL = "kws_micronet_m";
constexpr const char* KWS_OUTPUT_SCALE = "0.05605359";
constexpr const char* MFCC_SCALE = "0.20109497";
constexpr const char* MFCC_ZP = "-5";

inline const Pipeline PIPELINE{
    .name = "E8 Mic VAD/KWS",
    .chains =
        {
            {
                .id = VAD_CHAIN_ID,
                .name = "VadChain",
                .nodes =
                    {
                        {.id = NodeMic,
                         .host = HostHp,
                         .parameters =
                             {
                                 // One of the DevKit's onboard microphones
                                 {.name = "channels", .value = "4"},
                                 // One VAD step: 60 ms at 16 kHz
                                 {.name = "num_samples", .value = "960"},
                                 // PDM_MODE_HIGH_QUALITY_512_CLK_FRQ: 16 kHz
                                 {.name = "mode", .value = "2"},
                             }},
                        {.id = NodeVad,
                         .host = HostHe,
                         .parameters =
                             {
                                 {.name = "model", .value = VAD_MODEL},
                                 {.name = "input_scale", .value = MFCC_SCALE},
                                 {.name = "input_zp", .value = MFCC_ZP},
                                 {.name = "output_scale", .value = VAD_OUTPUT_SCALE},
                             }},
                        {.id = NodeVadControl,
                         .host = HostHp,
                         .parameters =
                             {
                                 {.name = "onset_frames", .value = "2"},
                                 {.name = "hangover_frames", .value = "10"},
                                 // The model can read steady noise as _unknown_
                                 {.name = "floor_dbfs", .value = "-55"},
                             }},
                    },
            },
        },
    .topology = {{HostHp, HostHe}},
    .manager_host = HostHp,
    .host_names = {{HostHp, "RTSS-HP"}, {HostHe, "RTSS-HE"}},
};

// The KWS tap node's parameters (PipelineManager::init_tap())
inline ParameterValues kws_params()
{
    return {
        {.name = "model", .value = KWS_MODEL},
        {.name = "input_scale", .value = MFCC_SCALE},
        {.name = "input_zp", .value = MFCC_ZP},
        {.name = "output_scale", .value = KWS_OUTPUT_SCALE},
        {.name = "keyword", .value = "yes"},
        // Arm's evaluation kit's default
        {.name = "threshold", .value = "0.7"},
    };
}

// The rings in global SRAM0, clear of the A32 stub at its start: HP->HE, then HE->HP. A
// microphone block is 3.75 KiB, so each ring holds a few.
inline constexpr uintptr_t SHM_RINGS_BASE = 0x02200000U;
inline constexpr size_t SHM_RING_BYTES = 0x8000U;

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
