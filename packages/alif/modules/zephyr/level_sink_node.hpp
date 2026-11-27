/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <zephyr/kernel.h>

#include "atl/algorithm.hpp"
#include "atl/cmath.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Consumes float blocks and, about once a second, logs per channel:
//   rms   total RMS, dBFS
//   ac    RMS with the DC removed (the signal or noise floor), dBFS
//   peak  largest magnitude, dBFS
//   dc    mean, linear
//   clip  samples at full scale
// and the sample rate measured from the blocks' arrival. dBFS is 20*log10(x) with full scale = 1.0
// (a full-scale sine reads -3.0 dBFS RMS); silence is clamped to FLOOR_DBFS. Logs to the including
// file's log module.
class LevelSinkNode : public Node
{
public:
    static constexpr int64_t REPORT_PERIOD_MS = 1000;
    static constexpr uint32_t MAX_CHANNELS = 8;
    static constexpr float FLOOR_DBFS = -140.0F;
    // AlifPdmNode outputs int16 / 32768: the largest positive sample is 32767 / 32768
    static constexpr float CLIP_LEVEL = 32767.0F / 32768.0F;

    LevelSinkNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    bool configure(RcBuffer input, atl::Span<const ParameterValue> /*params*/) override
    {
        m_input = atl::move(input);
        m_output = nullptr;
        return m_input != nullptr && m_input->get_cfg().is_floating_point;
    }

    void poll() override
    {
        if (!m_input->is_filled()) {
            return;
        }
        const uint32_t channels = atl::min(m_input->channels(), MAX_CHANNELS);
        const uint32_t samples = m_input->elements_per_channel();
        for (uint32_t ch = 0; ch < channels; ++ch) {
            const float* data = m_input->channel_data<float>(ch);
            Stats& st = m_stats[ch];
            for (uint32_t i = 0; i < samples; ++i) {
                const float magnitude = data[i] < 0.0F ? -data[i] : data[i];
                st.peak = atl::max(st.peak, magnitude);
                if (magnitude >= CLIP_LEVEL) {
                    ++st.clipped;
                }
                // Relative to the last window's mean: a large DC offset would otherwise swamp
                // the small AC part in float precision
                const float d = data[i] - st.dc_ref;
                st.sum += d;
                st.sum_sq += d * d;
            }
        }
        m_stat_samples += samples;
        m_input->mark_empty();

        // Rate: samples that arrived after the block that opened the window, over the time since
        const int64_t now_ms = k_uptime_get();
        if (m_window_start_ms < 0) {
            m_window_start_ms = now_ms;
            return;
        }
        m_rate_samples += samples;
        const int64_t elapsed_ms = now_ms - m_window_start_ms;
        if (elapsed_ms < REPORT_PERIOD_MS) {
            return;
        }
        const auto rate_hz =
            static_cast<unsigned>(static_cast<int64_t>(m_rate_samples) * 1000 / elapsed_ms);
        const auto n = static_cast<float>(m_stat_samples);
        for (uint32_t ch = 0; ch < channels; ++ch) {
            Stats& st = m_stats[ch];
            const float mean_d = st.sum / n;
            const float var = atl::max(st.sum_sq / n - mean_d * mean_d, 0.0F);
            const float dc = st.dc_ref + mean_d;
            DXRT_LOG_INF(
                "ch%u rms %.1f ac %.1f peak %.1f dBFS dc %.6f clip %u",
                static_cast<unsigned>(ch),
                static_cast<double>(to_dbfs(atl::sqrtf(var + dc * dc))),
                static_cast<double>(to_dbfs(atl::sqrtf(var))),
                static_cast<double>(to_dbfs(st.peak)),
                static_cast<double>(dc),
                static_cast<unsigned>(st.clipped)
            );
            st = Stats{.dc_ref = dc};
        }
        DXRT_LOG_INF("%u Hz measured, %u channels", rate_hz, static_cast<unsigned>(channels));
        m_stat_samples = 0;
        m_rate_samples = 0;
        m_window_start_ms = now_ms;
    }

private:
    struct Stats
    {
        float dc_ref = 0.0F;
        float sum = 0.0F;
        float sum_sq = 0.0F;
        float peak = 0.0F;
        uint32_t clipped = 0;
    };

    static float to_dbfs(float linear)
    {
        return linear > 0.0F ? atl::max(20.0F * atl::log10f(linear), FLOOR_DBFS) : FLOOR_DBFS;
    }

    Stats m_stats[MAX_CHANNELS] = {};
    uint32_t m_stat_samples = 0;
    uint32_t m_rate_samples = 0;
    int64_t m_window_start_ms = -1;
};

} // namespace ADI::dxrt
