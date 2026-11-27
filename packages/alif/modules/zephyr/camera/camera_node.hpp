/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "core/node.hpp"

struct video_buffer;

namespace ADI::dxrt {

// Snapshots the devicetree's `cam` into its `camera_frame`: 1296x972 RAW10 frames, one uint16_t
// per pixel, one channel per row.
class CameraNode : public Node
{
public:
    CameraNode(NodeId id, atl::String name) : Node(id, atl::move(name)) {}

    ~CameraNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    void start() override { m_running = true; }

    void stop() override { m_running = false; }

    void pause() override { m_running = false; }

    void resume() override { m_running = true; }

    void poll() override;

private:
    bool bring_up();
    bool start_capture();
    void abort_capture();
    void log_timing(int64_t now_ms);

    // Every TIMING_EVERY frames, logs the mean time of a snapshot's start (stream start, the
    // sensor's I2C writes), of its capture (start to frame) and the wait for the chain between
    static constexpr uint32_t TIMING_EVERY = 100;

    video_buffer* m_buffer = nullptr;
    bool m_running = false;
    bool m_capturing = false;
    int64_t m_capture_ms = 0;
    int64_t m_done_ms = -1;
    uint32_t m_frames = 0;
    uint32_t m_start_us = 0;
    int64_t m_sum_start_us = 0;
    int64_t m_sum_capture_ms = 0;
    int64_t m_sum_wait_ms = 0;
};

} // namespace ADI::dxrt
