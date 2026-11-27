/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "micronet_classifier.hpp"

#include <math.h>
#include <zephyr/kernel.h>

#include "alif/modules/micronet/micronet_labels.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(micronet, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

MicroNetClassifier::MicroNetClassifier(NodeId id) : m_model(id, "MICRONET_MODEL") {}

bool MicroNetClassifier::configure(atl::Span<const ParameterValue> params)
{
    for (const auto& p : params) {
        if (p.name == "input_scale") {
            m_input_scale = p.value.parse<float>().get_or(1.0F);
        } else if (p.name == "input_zp") {
            m_input_zp = p.value.parse<int32_t>().get_or(0);
        } else if (p.name == "output_scale") {
            m_output_scale = p.value.parse<float>().get_or(1.0F);
        }
    }
    if (m_model_input != nullptr) {
        return true;
    }

    auto model_input =
        atl::make_rc<Buffer>(BufferConfig::interleaved<int8_t>(MicroNetMfccWindow::INPUT_ELEMENTS));
    if (model_input == nullptr || !m_model.configure(model_input, params)) {
        return false;
    }
    if (m_model.get_output()->size() != MICRONET_NUM_CLASSES) {
        DXRT_LOG_ERR(
            "model output is %u B, expected the %u MicroNet classes",
            static_cast<unsigned>(m_model.get_output()->size()),
            static_cast<unsigned>(MICRONET_NUM_CLASSES)
        );
        return false;
    }
    m_model_input = atl::move(model_input);
    return true;
}

atl::Option<MicroNetClassifier::Result> MicroNetClassifier::classify()
{
    if (m_model_input == nullptr) {
        return atl::None;
    }
    m_window.get_input(reinterpret_cast<int8_t*>(m_model_input->data()), m_input_scale, m_input_zp);
    m_model_input->mark_filled();
    const uint32_t start = k_cycle_get_32();
    m_model.poll();
    m_inference_us = k_cyc_to_us_floor32(k_cycle_get_32() - start);

    RcBuffer out = m_model.get_output();
    if (!out->is_filled()) {
        return atl::None;
    }
    const auto* scores = reinterpret_cast<const int8_t*>(out->data());
    // Softmax of the dequantised scores (the zero point cancels out)
    uint32_t top = 0;
    for (uint32_t i = 1; i < MICRONET_NUM_CLASSES; i++) {
        if (scores[i] > scores[top]) {
            top = i;
        }
    }
    float sum = 0.0F;
    for (uint32_t i = 0; i < MICRONET_NUM_CLASSES; i++) {
        sum += expf(m_output_scale * static_cast<float>(scores[i] - scores[top]));
    }
    out->mark_empty();
    return atl::Some(Result{.label = top, .score = 1.0F / sum});
}

} // namespace ADI::dxrt
