/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>
#include <string.h>

#include "atl/algorithm.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Consumes float blocks and logs a count and the block's peak every LOG_EVERY blocks.
// Logs to the including file's log module.
class LogSinkNode : public Node
{
public:
    static constexpr uint32_t LOG_EVERY = 1000;

    LogSinkNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    bool configure(RcBuffer input, atl::Span<const ParameterValue> /*params*/) override
    {
        m_input = atl::move(input);
        m_output = nullptr;
        return true;
    }

    void poll() override
    {
        if (!m_input->is_filled()) {
            return;
        }
        if (++m_blocks % LOG_EVERY == 0) {
            float peak = 0.0F;
            const size_t samples = m_input->get_cfg().total_size() / sizeof(float);
            for (size_t i = 0; i < samples; i++) {
                float sample = 0.0F;
                memcpy(&sample, m_input->data() + (i * sizeof(float)), sizeof(sample));
                peak = atl::max(peak, sample < 0.0F ? -sample : sample);
            }
            DXRT_LOG_INF("%u blocks, peak %f", m_blocks, static_cast<double>(peak));
        }
        m_input->mark_empty();
    }

private:
    uint32_t m_blocks = 0;
};

} // namespace ADI::dxrt
