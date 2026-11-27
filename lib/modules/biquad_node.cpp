/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/biquad_node.hpp"

#include "atl/string_utility.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"
#include "modules/biquad.hpp"

DXRT_LOG_MODULE_REGISTER(biquad_node, DXRT_LOG_LEVEL);

using namespace ADI::dxrt;

BiquadNode::BiquadNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    DXRT_LOG_INF("Created %s (id=%llu)", name.c_str(), id);
}

BiquadNode::~BiquadNode()
{
    stop();
}

atl::Span<const DynamicParameter> BiquadNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_FILTER_TYPE},
        {.name = PARAM_FREQUENCY},
        {.name = PARAM_GAIN_DB},
        {.name = PARAM_NUM_SECTIONS},
        {.name = PARAM_Q},
        {.name = PARAM_SAMPLE_RATE},
        {.name = PARAM_SOS_COEFFICIENTS},
        {.name = PARAM_SOS_GAINS},
    };

    return params;
}

atl::String BiquadNode::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_FREQUENCY) {
        return atl::String::from(m_config.frequency);
    }
    if (name == PARAM_GAIN_DB) {
        return atl::String::from(m_config.gain_db);
    }
    if (name == PARAM_NUM_SECTIONS) {
        return atl::String::from(static_cast<int>(m_config.num_sections));
    }
    if (name == PARAM_Q) {
        return atl::String::from(m_config.q);
    }
    if (name == PARAM_SAMPLE_RATE) {
        return atl::String::from(m_config.sample_rate);
    }
    return {};
}

void BiquadNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    if (name == PARAM_FILTER_TYPE) {
        m_config.filter_type = Biquad::type_from_string(value).get_or_default();
        m_config.has_manual_coeffs = false;
    } else if (name == PARAM_FREQUENCY) {
        // Support "low;high" pair for BPF band edges
        atl::StringView parts[2];
        size_t n = atl::SplitIterator::to_array(value, ';', parts, 2);

        if (n >= 2) {
            float low = parts[0].parse<float>().get_or_default();
            float high = parts[1].parse<float>().get_or_default();
            if (low > 0.0f && high > low) {
                m_config.freq_low = low;
                m_config.freq_high = high;

                m_config.frequency = atl::sqrtf(low * high); // geometric mean
                m_config.q = m_config.frequency / (high - low);
            } else {
                DXRT_LOG_WRN("Invalid frequency range: low=%.2f, high=%.2f", low, high);
            }
        } else {
            float freq = value.parse<float>().get_or_default();
            if (freq > 0.0f) {
                m_config.frequency = freq;
                m_config.freq_low = 0.0f;
                m_config.freq_high = 0.0f;
            } else {
                DXRT_LOG_WRN("Invalid frequency value: %.2f", freq);
            }
        }
    } else if (name == PARAM_GAIN_DB) {
        m_config.gain_db = value.parse<float>().get_or_default();
    } else if (name == PARAM_NUM_SECTIONS) {
        uint16_t n = value.parse<uint16_t>().get_or_default();
        m_config.num_sections = n;
    } else if (name == PARAM_Q) {
        float q = value.parse<float>().get_or_default();
        if (q > 0.0f) {
            m_config.q = q;
        }
    } else if (name == PARAM_SAMPLE_RATE) {
        float fs = value.parse<float>().get_or_default();
        if (fs > 0.0f) {
            m_config.sample_rate = fs;
        }
    } else if (name == PARAM_SOS_COEFFICIENTS) {
        // Expected format:
        //   6-value: "b0,b1,b2,a0,a1,a2"  (a0 expected to be 1, normalized in code if not)
        static constexpr uint8_t EXPECTED_NUM_COEFFS = 6;
        m_config.has_manual_coeffs = true;
        m_config.sos_coeff.clear();

        for (atl::SplitIterator sect_it(value, ';'); sect_it; ++sect_it) {
            atl::StringView vals[EXPECTED_NUM_COEFFS];
            size_t n = atl::SplitIterator::to_array(*sect_it, ',', vals, EXPECTED_NUM_COEFFS);

            if (n < EXPECTED_NUM_COEFFS - 1) {
                DXRT_LOG_WRN("Not enough coefficients for section, skipping");
                continue;
            }

            m_config.sos_coeff.push_back(
                Biquad::Coefficients::from_raw(
                    vals[0].parse<float>().get_or_default(),
                    vals[1].parse<float>().get_or_default(),
                    vals[2].parse<float>().get_or_default(),
                    vals[3].parse<float>().get_or_default(),
                    vals[4].parse<float>().get_or_default(),
                    vals[5].parse<float>().get_or_default()
                )
            );
        }

        m_config.num_sections = m_config.sos_coeff.size();

        DXRT_LOG_INF("MANUAL SOS: %hu sections", m_config.num_sections);
        for (size_t s = 0; s < m_config.num_sections; ++s) {
            const auto& c = m_config.sos_coeff[s];
            DXRT_LOG_DBG(
                "COEFFS[%zu]: B0=%.9f B1=%.9f B2=%.9f A1=%.9f A2=%.9f G=%.9f",
                s,
                c.b0,
                c.b1,
                c.b2,
                c.a1,
                c.a2,
                c.gain
            );
        }

        reset_state();
    } else if (name == PARAM_SOS_GAINS) {
        // Expected format: "g0;g1;...;gM" — per-section scale values
        uint16_t idx = 0;
        for (atl::SplitIterator it(value, ';'); it && idx < m_config.sos_coeff.size();
             ++it, ++idx) {
            float g = (*it).parse<float>().get_or_default();
            if (g != 0.0f) {
                m_config.sos_coeff[idx].gain = g;
            }
        }

        for (size_t s = 0; s < m_config.sos_coeff.size(); ++s) {
            DXRT_LOG_DBG("SOS GAIN[%zu]=%.9f", s, m_config.sos_coeff[s].gain);
        }

        reset_state();
    }

    DXRT_LOG_DBG(
        "%.*s = %.*s",
        static_cast<int>(name.size()),
        name.data(),
        static_cast<int>(value.size()),
        value.data()
    );
}

bool BiquadNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_input = atl::move(input);

    // Process configuration parameters
    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    // Set up state based on input buffer
    if (m_input != nullptr) {
        const auto& buf_cfg = m_input->get_cfg();
        m_config.df1_state.resize(buf_cfg.channels_count);

        auto cfg = m_input->get_cfg();
        cfg.layout = BufferLayout::Deinterleaved;
        m_output = atl::make_rc<Buffer>(cfg);

        DXRT_LOG_DBG(
            "%u channels, %u samples/channel", buf_cfg.channels_count, buf_cfg.elements_per_channel
        );
    }

    if (!m_config.has_manual_coeffs) {
        DXRT_LOG_INF("Configure coefficients with design strategy");
        Biquad::DesignParams design_params = {
            .sample_rate = m_config.sample_rate,
            .frequency = m_config.frequency,
            .q = m_config.q,
            .gain_db = m_config.gain_db,
        };

        Biquad::Coefficients coeffs = Biquad::design(m_config.filter_type, design_params);

        m_config.sos_coeff.clear();
        for (size_t s = 0; s < m_config.num_sections; ++s) {
            m_config.sos_coeff.push_back(coeffs);
        }
    } else {
        DXRT_LOG_INF("Using manually configured coefficients");
    }

    reset_state();

    const char* type_str = Biquad::type_to_string(m_config.filter_type).c_str();
    const char* mode_str = m_config.has_manual_coeffs ? "manual" : type_str;

    DXRT_LOG_INF(
        "type=%s freq=%.6f q=%.6f gain_db=%.6f fs=%.6f sections=%zu",
        mode_str,
        m_config.frequency,
        m_config.q,
        m_config.gain_db,
        m_config.sample_rate,
        m_config.sos_coeff.size()
    );

    if (m_config.freq_low > 0.0f && m_config.freq_high > 0.0f) {
        DXRT_LOG_DBG(
            "BAND_EDGES: lower=%.6f upper=%.6f (derived center=%.6f Q=%.6f)",
            m_config.freq_low,
            m_config.freq_high,
            m_config.frequency,
            m_config.q
        );
    }

    for (size_t s = 0; s < m_config.sos_coeff.size(); ++s) {
        const auto& c = m_config.sos_coeff[s];
        DXRT_LOG_DBG(
            "COEFFS[%zu]: B0=%.9f B1=%.9f B2=%.9f A1=%.9f A2=%.9f G=%.9f",
            s,
            c.b0,
            c.b1,
            c.b2,
            c.a1,
            c.a2,
            c.gain
        );

        if (!c.is_stable()) {
            DXRT_LOG_WRN("Section %zu may be unstable!", s);
        }
    }

    return true;
}

void BiquadNode::reset_state()
{
    DXRT_LOG_DBG(
        "Resetting state for %zu channels, %zu sections",
        m_config.df1_state.size(),
        m_config.sos_coeff.size()
    );
    for (auto& ch : m_config.df1_state) {
        ch.resize(m_config.sos_coeff.size());
        for (size_t s = 0; s < m_config.sos_coeff.size(); ++s) {
            ch[s].reset();
        }
    }
}

void BiquadNode::poll()
{
    if (m_output == nullptr) {
        DXRT_LOG_ERR("No output buffer set, cannot process data");
        return;
    }

    // Convert input to deinterleaved layout for processing
    m_input->to_deinterleaved(*m_output);

    const size_t num_sections = m_config.sos_coeff.size();
    const uint32_t num_channels = m_output->channels();
    const uint32_t N = m_output->elements_per_channel();

    for (uint32_t ch = 0; ch < num_channels; ch++) {
        float* ch_data = m_output->channel_data<float>(ch);

        DXRT_LOG_DBG("Input CH%u", ch);
        for (uint32_t i = 0; i < N; ++i) {
            DXRT_LOG_DBG("%.6f", static_cast<double>(ch_data[i]));
        }

        // DF1 cascade
        for (size_t s = 0; s < num_sections; ++s) {
            m_config.df1_state[ch][s].process_block(ch_data, N, m_config.sos_coeff[s]);
        }

        DXRT_LOG_DBG("Output CH%u", ch);
        for (uint32_t i = 0; i < N; ++i) {
            DXRT_LOG_DBG("%.6f", static_cast<double>(ch_data[i]));
        }
    }

    m_input->mark_empty();
    m_output->mark_filled();
}
