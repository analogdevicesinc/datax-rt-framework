/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
#pragma once

#include "core/message_link.hpp"

namespace ADI::dxrt {

/**
 * @brief Transport layer for single-host pipelines
 *
 * A no-op link that immediately delivers control messages locally.
 * Used when all pipeline segments run on the same host.
 */
class LocalLink final : public MessageLink
{
    HostMessageHandler* m_host_listener = nullptr;
    PipelineMessageHandler* m_pipeline_listener = nullptr;

public:
    LocalLink() = default;

    [[nodiscard]] HostId get_host_id() const override { return 0; }

    bool connect(atl::Span<const HostId>) override { return true; }

    // NOLINTBEGIN(modernize-use-nodiscard)
    bool send(const DataMessage& msg) const override
    {
        if (m_host_listener) {
            m_host_listener->on_data_message(msg);
        }
        return true;
    }

    bool send(const ControlMessage& msg) const override
    {
        if (m_host_listener) {
            m_host_listener->on_control_message(msg);
        }
        return true;
    }

    bool send(const NodeInfoMessage& msg) const override
    {
        if (m_pipeline_listener) {
            m_pipeline_listener->on_node_info(msg);
        }
        return true;
    }

    bool send(const SetParamMessage& msg) const override
    {
        if (m_host_listener) {
            m_host_listener->on_set_param_message(msg);
        }
        return true;
    }

    bool send(const TapMessage& msg) const override
    {
        if (m_host_listener) {
            m_host_listener->on_tap_message(msg);
        }
        return true;
    }

    // NOLINTEND(modernize-use-nodiscard)

    void set_listener(HostMessageHandler* host, PipelineMessageHandler* pipeline) override
    {
        m_host_listener = host;
        m_pipeline_listener = pipeline;
    }

    void poll() const override {}
};

} // namespace ADI::dxrt
