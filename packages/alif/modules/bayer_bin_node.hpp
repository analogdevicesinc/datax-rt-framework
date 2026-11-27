/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "alif/modules/rgb8.hpp"
#include "atl/algorithm.hpp"
#include "atl/string.hpp"
#include "core/buffer.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Bins each 2x2 Bayer quad of a RAW10 frame (uint16_t pixels, one channel per row) into one 8-bit
// pixel, at half the width and height:
//   grey  the four 10-bit values summed and scaled to 8 bits. Output: uint8_t, one channel per row.
//   rgb   the quad's red, the mean of its two greens and its blue, each times its white-balance
//         gain, scaled to 8 bits. Output: Rgb8, one channel per row.
// "pattern" is the colour of the quad's top-left, top-right, bottom-left and bottom-right pixel.
class BayerBinNode : public Node
{
public:
    static constexpr atl::StringView PARAM_FORMAT = "format";
    static constexpr atl::StringView PARAM_PATTERN = "pattern";
    static constexpr atl::StringView PARAM_GAIN_R = "gain_r";
    static constexpr atl::StringView PARAM_GAIN_G = "gain_g";
    static constexpr atl::StringView PARAM_GAIN_B = "gain_b";
    static constexpr atl::StringView FORMAT_GREY = "grey";
    static constexpr atl::StringView FORMAT_RGB = "rgb";

    BayerBinNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        static constexpr DynamicParameter params[] = {
            {.name = PARAM_FORMAT},
            {.name = PARAM_PATTERN},
            {.name = PARAM_GAIN_R},
            {.name = PARAM_GAIN_G},
            {.name = PARAM_GAIN_B},
        };
        return params;
    }

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override
    {
        atl::StringView pattern = "grbg";
        float gains[3] = {1.0F, 1.0F, 1.0F};
        for (const auto& p : params) {
            if (p.name == PARAM_FORMAT) {
                const atl::StringView format = p.value;
                if (format == FORMAT_RGB) {
                    m_rgb = true;
                } else if (format == FORMAT_GREY) {
                    m_rgb = false;
                } else {
                    return false;
                }
            } else if (p.name == PARAM_PATTERN) {
                pattern = p.value;
            } else if (p.name == PARAM_GAIN_R) {
                gains[0] = p.value.parse<float>().get_or(gains[0]);
            } else if (p.name == PARAM_GAIN_G) {
                gains[1] = p.value.parse<float>().get_or(gains[1]);
            } else if (p.name == PARAM_GAIN_B) {
                gains[2] = p.value.parse<float>().get_or(gains[2]);
            }
        }

        m_input = atl::move(input);
        if (m_input == nullptr || m_input->get_cfg().element_size != sizeof(uint16_t)
            || m_input->layout() != BufferLayout::Deinterleaved) {
            return false;
        }
        const uint32_t width = m_input->elements_per_channel() / 2;
        const uint32_t height = m_input->channels() / 2;
        if (!m_rgb) {
            m_output = atl::make_rc<Buffer>(BufferConfig::deinterleaved<uint8_t>(width, height));
            return m_output != nullptr;
        }

        if (!parse_pattern(pattern)) {
            return false;
        }
        for (uint32_t c = 0; c < 3; c++) {
            // Q8, from a 10-bit red or blue, or the sum of two 10-bit greens (11 bits), to 8 bits
            const float shift = c == 1 ? 8.0F : 4.0F;
            m_gain[c] = static_cast<uint32_t>(atl::max(gains[c], 0.0F) * 256.0F / shift + 0.5F);
        }
        m_output = atl::make_rc<Buffer>(BufferConfig::deinterleaved<Rgb8>(width, height));
        return m_output != nullptr;
    }

    void poll() override
    {
        if (!m_input->is_filled() || m_output->is_filled()) {
            return;
        }
        if (m_rgb) {
            bin_rgb();
        } else {
            bin_grey();
        }
        m_input->mark_empty();
        m_output->mark_filled();
    }

private:
    // Quad positions: 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right
    bool parse_pattern(atl::StringView pattern)
    {
        if (pattern.size() != 4) {
            return false;
        }
        uint32_t reds = 0;
        uint32_t blues = 0;
        uint32_t greens = 0;
        for (uint32_t i = 0; i < 4; i++) {
            const char c = pattern[i];
            if (c == 'r' || c == 'R') {
                m_red = i;
                reds++;
            } else if (c == 'b' || c == 'B') {
                m_blue = i;
                blues++;
            } else if (c == 'g' || c == 'G') {
                m_green[greens < 2 ? greens : 1] = i;
                greens++;
            } else {
                return false;
            }
        }
        return reds == 1 && blues == 1 && greens == 2;
    }

    void bin_grey()
    {
        const uint32_t width = m_output->elements_per_channel();
        for (uint32_t y = 0; y < m_output->channels(); y++) {
            const auto* top = m_input->channel_data<uint16_t>(2 * y);
            const auto* bottom = m_input->channel_data<uint16_t>(2 * y + 1);
            auto* out = m_output->channel_data<uint8_t>(y);
            for (uint32_t x = 0; x < width; x++) {
                const unsigned sum =
                    top[2 * x] + top[2 * x + 1] + bottom[2 * x] + bottom[2 * x + 1];
                out[x] = static_cast<uint8_t>(sum >> 4);
            }
        }
    }

    void bin_rgb()
    {
        const uint32_t width = m_output->elements_per_channel();
        const auto to_u8 = [](uint32_t v, uint32_t gain) {
            return static_cast<uint8_t>(atl::min<uint32_t>((v * gain + 128) >> 8, 255));
        };
        for (uint32_t y = 0; y < m_output->channels(); y++) {
            const auto* top = m_input->channel_data<uint16_t>(2 * y);
            const auto* bottom = m_input->channel_data<uint16_t>(2 * y + 1);
            auto* out = m_output->channel_data<Rgb8>(y);
            for (uint32_t x = 0; x < width; x++) {
                const uint32_t quad[4] = {
                    top[2 * x], top[2 * x + 1], bottom[2 * x], bottom[2 * x + 1]
                };
                out[x] = Rgb8{
                    .r = to_u8(quad[m_red], m_gain[0]),
                    .g = to_u8(quad[m_green[0]] + quad[m_green[1]], m_gain[1]),
                    .b = to_u8(quad[m_blue], m_gain[2]),
                };
            }
        }
    }

    bool m_rgb = false;
    uint32_t m_red = 0;
    uint32_t m_green[2] = {1, 2};
    uint32_t m_blue = 3;
    // Per channel R, G, B: white-balance gain and the scaling to 8 bits, Q8
    uint32_t m_gain[3] = {64, 32, 64};
};

} // namespace ADI::dxrt
