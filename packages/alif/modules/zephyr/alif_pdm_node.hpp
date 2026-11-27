/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#ifdef CONFIG_ALIF_PDM

#    include <stdint.h>
#    include <zephyr/kernel.h>

#    include "atl/string.hpp"
#    include "atl/vector.hpp"
#    include "core/node.hpp"

namespace ADI::dxrt {

/**
 * @brief Source node for Alif Ensemble PDM microphones (Zephyr DMIC API + Alif PDM driver)
 *
 * Captures the selected PDM channels and outputs deinterleaved float blocks in [-1, 1).
 * The defaults capture the E8 DevKit's two onboard microphones (PDM channels 4 and 5).
 * The devicetree must provide the `pdm` node (see the dxrt-alif-pdm snippet).
 */
class AlifPdmNode : public Node
{
public:
    static constexpr atl::StringView PARAM_CHANNELS = "channels";
    static constexpr atl::StringView PARAM_NUM_SAMPLES = "num_samples";
    static constexpr atl::StringView PARAM_MODE = "mode";

    static constexpr uint8_t MAX_CHANNELS = 8;
    static constexpr atl::StringView DEFAULT_CHANNELS = "4;5";

    AlifPdmNode(NodeId id, atl::String name);
    ~AlifPdmNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void stop() override;
    void pause() override;
    void resume() override;
    void poll() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

private:
    static constexpr uint32_t NUM_DRIVER_BLOCKS = 8;

    bool parse_channels(atl::StringView value);
    bool configure_driver();
    void configure_channel(uint8_t channel);
    void trigger(bool run);

    atl::String m_channels_param{DEFAULT_CHANNELS};
    uint8_t m_channels[MAX_CHANNELS] = {};
    uint8_t m_num_channels = 0;
    uint32_t m_num_samples = 256;
    uint8_t m_mode = 1; // PDM_MODE_STANDARD_VOICE_512_CLK_FRQ

    // Words, so the slab gets the 4-byte alignment k_mem_slab_init() requires
    atl::Vector<uint32_t> m_slab_storage;
    k_mem_slab m_slab{};
    uint32_t m_block_bytes = 0;
    bool m_running = false;
    uint32_t m_dropped_blocks = 0;
};

} // namespace ADI::dxrt

#endif
