/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "camera_node.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(camera, DXRT_LOG_LEVEL);

#include <zephyr/cache.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/video.h>
#include <zephyr/kernel.h>
#include <zephyr/video/video.h>

using namespace ADI::dxrt;

namespace {

// The OV5675's 1296x972 binned mode
constexpr uint16_t WIDTH = 1296;
constexpr uint16_t HEIGHT = 972;
constexpr size_t FRAME_PIXELS = static_cast<size_t>(WIDTH) * HEIGHT;
constexpr size_t FRAME_BYTES = FRAME_PIXELS * sizeof(uint16_t);

const device* const CAMERA = DEVICE_DT_GET(DT_NODELABEL(cam));

#define CAMERA_FRAME DT_NODELABEL(camera_frame)
static_assert(DT_REG_SIZE(CAMERA_FRAME) >= FRAME_BYTES, "camera_frame can't hold a frame");
auto* const FRAME = reinterpret_cast<uint16_t*>(DT_REG_ADDR(CAMERA_FRAME));

// A frame takes ~35 ms
constexpr int64_t CAPTURE_TIMEOUT_MS = 1000;

} // namespace

// Frees the pool slot for the next load
CameraNode::~CameraNode()
{
    if (m_capturing) {
        abort_capture();
    }
    if (m_buffer != nullptr) {
        video_buffer_release(m_buffer);
    }
}

bool CameraNode::bring_up()
{
    if (!device_is_ready(CAMERA)) {
        DXRT_LOG_ERR("%s not ready", CAMERA->name);
        return false;
    }
    // The fork's drivers call RAW10 Y10P, but the CPI writes it unpacked, 16 bits per pixel
    video_format fmt = {};
    fmt.type = VIDEO_BUF_TYPE_OUTPUT;
    fmt.pixelformat = VIDEO_PIX_FMT_Y10P;
    fmt.width = WIDTH;
    fmt.height = HEIGHT;
    fmt.pitch = WIDTH * sizeof(uint16_t);
    const int ret = video_set_format(CAMERA, &fmt);
    if (ret != 0) {
        DXRT_LOG_ERR("%ux%u RAW10: %d", WIDTH, HEIGHT, ret);
        return false;
    }
    m_buffer = video_import_buffer(reinterpret_cast<uint8_t*>(FRAME), FRAME_BYTES);
    if (m_buffer == nullptr) {
        DXRT_LOG_ERR("no video buffer slot for the frame");
        return false;
    }
    m_buffer->type = VIDEO_BUF_TYPE_OUTPUT;
    DXRT_LOG_INF("%ux%u RAW10 into %p", WIDTH, HEIGHT, static_cast<void*>(FRAME));
    return true;
}

// One snapshot: the CPI driver stops the stream again once its only buffer is filled
bool CameraNode::start_capture()
{
    const uint32_t start_cycles = k_cycle_get_32();
    int ret = video_enqueue(CAMERA, m_buffer);
    if (ret == 0) {
        ret = video_stream_start(CAMERA, VIDEO_BUF_TYPE_OUTPUT);
    }
    if (ret != 0) {
        DXRT_LOG_ERR("capture start: %d", ret);
        return false;
    }
    m_capturing = true;
    m_capture_ms = k_uptime_get();
    m_start_us = k_cyc_to_us_floor32(k_cycle_get_32() - start_cycles);
    if (m_done_ms >= 0) {
        m_sum_wait_ms += m_capture_ms - m_done_ms;
    }
    return true;
}

void CameraNode::log_timing(int64_t now_ms)
{
    m_sum_start_us += m_start_us;
    m_sum_capture_ms += now_ms - m_capture_ms;
    m_done_ms = now_ms;
    if (++m_frames % TIMING_EVERY != 0) {
        return;
    }
    DXRT_LOG_INF(
        "frame %u: start %u us, capture %u ms, wait for the chain %u ms (means)",
        static_cast<unsigned>(m_frames),
        static_cast<unsigned>(m_sum_start_us / TIMING_EVERY),
        static_cast<unsigned>(m_sum_capture_ms / TIMING_EVERY),
        static_cast<unsigned>(m_sum_wait_ms / TIMING_EVERY)
    );
    m_sum_start_us = 0;
    m_sum_capture_ms = 0;
    m_sum_wait_ms = 0;
}

// Stopping the stream hands the buffer back, unfilled
void CameraNode::abort_capture()
{
    video_stream_stop(CAMERA, VIDEO_BUF_TYPE_OUTPUT);
    video_buffer* buffer = nullptr;
    video_dequeue(CAMERA, &buffer, K_NO_WAIT);
    m_capturing = false;
}

bool CameraNode::configure(RcBuffer /*input*/, atl::Span<const ParameterValue> /*params*/)
{
    if (m_buffer == nullptr && !bring_up()) {
        return false;
    }
    m_output = atl::make_rc<Buffer>(
        reinterpret_cast<uint8_t*>(FRAME), BufferConfig::deinterleaved<uint16_t>(WIDTH, HEIGHT)
    );
    return true;
}

void CameraNode::poll()
{
    if (!m_running || m_output->is_filled()) {
        return;
    }
    if (!m_capturing) {
        if (!start_capture()) {
            DXRT_LOG_ERR("camera stopped");
            m_running = false;
        }
        return;
    }
    video_buffer* buffer = nullptr;
    if (video_dequeue(CAMERA, &buffer, K_NO_WAIT) != 0) {
        if (k_uptime_get() - m_capture_ms > CAPTURE_TIMEOUT_MS) {
            DXRT_LOG_ERR("no frame in %d ms, retrying", static_cast<int>(CAPTURE_TIMEOUT_MS));
            abort_capture();
        }
        return;
    }
    m_capturing = false;
    log_timing(k_uptime_get());
    sys_cache_data_invd_range(FRAME, FRAME_BYTES);
    m_output->mark_filled();
}
