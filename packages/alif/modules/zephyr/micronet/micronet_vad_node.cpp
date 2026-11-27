/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "micronet_vad_node.hpp"

#include <math.h>

#include "core/buffer.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(micronet_vad, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

bool MicroNetVadNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_input = atl::move(input);
    m_output = nullptr;
    if (m_input == nullptr || !m_input->get_cfg().is_floating_point) {
        DXRT_LOG_ERR("the VAD takes float audio");
        return false;
    }
    if (!m_classifier.configure(params)) {
        return false;
    }
    m_classifier.reset();
    m_output = atl::make_rc<Buffer>(BufferConfig::interleaved<int8_t>(OUTPUT_SIZE));
    return m_output != nullptr;
}

void MicroNetVadNode::poll()
{
    if (m_output == nullptr || m_output->is_filled() || !m_input->is_filled()) {
        return;
    }
    const uint32_t frames =
        m_classifier.add_samples(m_input->channel_data<float>(0), m_input->elements_per_channel());
    m_input->mark_empty();
    if (frames == 0) {
        return;
    }

    const auto result = m_classifier.classify();
    if (result.is_none()) {
        return;
    }
    const float peak_dbfs = 20.0F * log10f(fmaxf(m_classifier.peak(), 1e-7F));
    auto* out = reinterpret_cast<int8_t*>(m_output->data());
    out[0] = static_cast<int8_t>(result.get_unsafe().label);
    out[1] = static_cast<int8_t>(fmaxf(roundf(peak_dbfs), -127.0F));
    m_output->mark_filled();
}

} // namespace ADI::dxrt
