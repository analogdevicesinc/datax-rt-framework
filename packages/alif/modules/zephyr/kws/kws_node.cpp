/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "kws_node.hpp"

#include <math.h>

#include "alif/modules/micronet/micronet_labels.hpp"
#include "alif/modules/zephyr/leds.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(kws, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    constexpr uint32_t DEFAULT_KEYWORD = 9; // "yes"

    void keyword_led_off(k_timer* /*timer*/)
    {
        set_led(LED_KEYWORD, /*on=*/false);
    }

    atl::Option<uint32_t> find_label(atl::StringView name)
    {
        for (uint32_t i = 0; i < MICRONET_SILENCE; i++) {
            if (name == MICRONET_LABELS[i]) {
                return atl::Some(i);
            }
        }
        return atl::None;
    }

} // namespace

KwsNode::KwsNode(NodeId id, atl::String name) :
    Node(id, atl::move(name)),
    m_classifier(id),
    m_keyword(DEFAULT_KEYWORD),
    m_last_word(MICRONET_SILENCE)
{
    k_timer_init(&m_led_timer, keyword_led_off, nullptr);
}

KwsNode::~KwsNode()
{
    k_timer_stop(&m_led_timer);
}

bool KwsNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    if (m_steps > 0) {
        DXRT_LOG_INF(
            "last tap: %u windows, mic peak %.0f dBFS, NPU %u us",
            static_cast<unsigned>(m_steps),
            static_cast<double>(20.0F * log10f(fmaxf(m_peak, 1e-7F))),
            static_cast<unsigned>(m_classifier.inference_us())
        );
    }
    for (const auto& p : params) {
        if (p.name == "keyword") {
            const auto keyword = find_label(p.value);
            if (keyword.is_none()) {
                DXRT_LOG_ERR("'%s' isn't one of the model's words", p.value.c_str());
                return false;
            }
            m_keyword = keyword.get_unsafe();
        } else if (p.name == "threshold") {
            m_threshold = p.value.parse<float>().get_or(DEFAULT_THRESHOLD);
        }
    }

    m_input = atl::move(input);
    m_output = nullptr;
    // init_tap() configures the node with no input
    if (m_input == nullptr) {
        return true;
    }
    if (!m_input->get_cfg().is_floating_point) {
        DXRT_LOG_ERR("KWS takes float audio");
        return false;
    }
    if (!m_classifier.configure(params)) {
        return false;
    }

    m_classifier.reset();
    m_pending_frames = 0;
    m_steps = 0;
    m_last_word = MICRONET_SILENCE;
    m_peak = 0.0F;
    DXRT_LOG_INF("listening for '%s'", MICRONET_LABELS[m_keyword]);
    return true;
}

void KwsNode::poll()
{
    if (m_input == nullptr || !m_input->is_filled()) {
        return;
    }
    m_pending_frames +=
        m_classifier.add_samples(m_input->channel_data<float>(0), m_input->elements_per_channel());
    m_input->mark_empty();

    while (m_pending_frames >= STEP_FRAMES) {
        m_pending_frames -= STEP_FRAMES;
        run_step();
    }
}

void KwsNode::run_step()
{
    const auto result = m_classifier.classify();
    if (result.is_none()) {
        return;
    }
    ++m_steps;
    m_peak = fmaxf(m_peak, m_classifier.peak());

    const auto [label, score] = result.get_unsafe();
    const bool word = label < MICRONET_SILENCE && score >= m_threshold;
    if (!word) {
        m_last_word = MICRONET_SILENCE;
        return;
    }
    if (label == m_keyword) {
        // Timer first, so a pending expiry can't turn the LED back off
        k_timer_start(&m_led_timer, K_MSEC(KEYWORD_LED_MS), K_NO_WAIT);
        set_led(LED_KEYWORD, /*on=*/true);
    }
    if (label != m_last_word) {
        DXRT_LOG_INF(
            "%s'%s' (%.2f)%s",
            label == m_keyword ? ">>> keyword " : "heard ",
            MICRONET_LABELS[label],
            static_cast<double>(score),
            label == m_keyword ? " <<<" : ""
        );
    }
    m_last_word = label;
}

} // namespace ADI::dxrt
