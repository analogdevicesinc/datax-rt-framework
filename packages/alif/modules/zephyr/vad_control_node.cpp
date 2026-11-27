/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "vad_control_node.hpp"

#include "alif/modules/micronet/micronet_labels.hpp"
#include "alif/modules/zephyr/leds.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(vad_control, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

bool VadControlNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    for (const auto& p : params) {
        if (p.name == "onset_frames") {
            m_onset_frames = p.value.parse<uint32_t>().get_or(DEFAULT_ONSET_FRAMES);
        } else if (p.name == "hangover_frames") {
            m_hangover_frames = p.value.parse<uint32_t>().get_or(DEFAULT_HANGOVER_FRAMES);
        } else if (p.name == "floor_dbfs") {
            m_floor_dbfs = p.value.parse<int32_t>().get_or(DEFAULT_FLOOR_DBFS);
        }
    }

    m_input = atl::move(input);
    m_output = nullptr;
    m_pending_frames = 0;
    m_frames = 0;
    m_speech_frames_in_period = 0;
    m_min_peak_in_period = 0;
    m_max_peak_in_period = INT8_MIN;
    if (m_speech_active) {
        set_listening(false);
    }

    if (m_input == nullptr || m_input->size() < VAD_OUTPUT_SIZE) {
        DXRT_LOG_ERR(
            "VAD output too small: have %u B, need %u B",
            m_input == nullptr ? 0U : static_cast<unsigned>(m_input->size()),
            static_cast<unsigned>(VAD_OUTPUT_SIZE)
        );
        return false;
    }

    DXRT_LOG_INF(
        "gating KWS: onset %u frames, hangover %u frames, floor %d dBFS",
        static_cast<unsigned>(m_onset_frames),
        static_cast<unsigned>(m_hangover_frames),
        static_cast<int>(m_floor_dbfs)
    );
    return true;
}

void VadControlNode::poll()
{
    if (!m_input->is_filled()) {
        return;
    }

    const auto* out = reinterpret_cast<const int8_t*>(m_input->data());
    const auto label = static_cast<uint32_t>(out[0]);
    const int32_t peak_dbfs = out[1];
    const bool speech = label != MICRONET_SILENCE && peak_dbfs > m_floor_dbfs;
    m_input->mark_empty();

    ++m_frames;
    m_speech_frames_in_period += speech ? 1U : 0U;
    m_min_peak_in_period = peak_dbfs < m_min_peak_in_period ? peak_dbfs : m_min_peak_in_period;
    m_max_peak_in_period = peak_dbfs > m_max_peak_in_period ? peak_dbfs : m_max_peak_in_period;
    if (m_frames % PROGRESS_EVERY_N_FRAMES == 0) {
        DXRT_LOG_INF(
            "VAD frame %u: %u/%u speech, peak %d to %d dBFS, KWS %s",
            static_cast<unsigned>(m_frames),
            static_cast<unsigned>(m_speech_frames_in_period),
            static_cast<unsigned>(PROGRESS_EVERY_N_FRAMES),
            static_cast<int>(m_min_peak_in_period),
            static_cast<int>(m_max_peak_in_period),
            m_speech_active ? "listening" : "off"
        );
        m_speech_frames_in_period = 0;
        m_min_peak_in_period = 0;
        m_max_peak_in_period = INT8_MIN;
    }

    if (speech == m_speech_active) {
        m_pending_frames = 0;
        return;
    }

    ++m_pending_frames;
    const uint32_t needed = speech ? m_onset_frames : m_hangover_frames;
    if (m_pending_frames < needed) {
        return;
    }

    m_pending_frames = 0;
    set_listening(speech);
}

void VadControlNode::set_listening(bool on)
{
    m_speech_active = on;
    set_led(LED_LISTENING, on);
    if (on) {
        DXRT_LOG_INF("speech detected, tapping the microphone into KWS");
        m_pm.set_tap(m_chain, m_tapped);
    } else {
        DXRT_LOG_INF("silence detected, KWS off");
        m_pm.clear_tap();
    }
}

} // namespace ADI::dxrt
