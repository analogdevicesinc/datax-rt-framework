/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "alif/modules/zephyr/ethos_inference_node.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

// Person detection on this core's Ethos-U NPU: fits the RGB frame into the model input, runs a
// detector whose graph decodes its own boxes (Synaptics' sr100_person_detection: per candidate a
// top-left and a bottom-right corner [N, 2], in input pixels, and a score [N, 1]), keeps the
// candidates scoring at least "threshold", removes overlaps (greedy NMS) and maps the boxes back
// to frame pixels. The model runs in an EthosInferenceNode this node owns (as the MicroNet nodes
// own theirs): this node finds its three outputs in that node's output block by shape and reads
// them with their quantization.
//
// Input: an RGB frame (Rgb8, deinterleaved: one row per channel, BayerBinNode's rgb format).
// Output: uint16_t, interleaved: the detection count, then max_detections slots of x1, y1, x2, y2
// (frame pixels) and score (per mille), best first; the slots past the count are zero. A failed
// inference gives an empty block, so the blocks stay one per frame.
class PersonDetectNode : public Node
{
public:
    static constexpr atl::StringView PARAM_MODEL = "model";
    static constexpr atl::StringView PARAM_THRESHOLD = "threshold";
    static constexpr atl::StringView PARAM_IOU = "iou";
    static constexpr atl::StringView PARAM_MAX_DETECTIONS = "max_detections";

    // Output values per detection
    static constexpr uint32_t FIELDS = 5;
    // Logs the inference time of the first inference, and every TIMING_EVERY inferences the
    // frame rate of the chain over them
    static constexpr uint32_t TIMING_EVERY = 100;

    PersonDetectNode(NodeId id, atl::String name);
    ~PersonDetectNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        // threshold and iou can also be changed while running (set_param)
        static constexpr DynamicParameter params[] = {
            {.name = PARAM_MODEL},
            {.name = PARAM_THRESHOLD},
            {.name = PARAM_IOU},
            {.name = PARAM_MAX_DETECTIONS},
        };
        return params;
    }

    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

private:
    struct Box
    {
        float x1;
        float y1;
        float x2;
        float y2;
        int8_t score;
    };

    // Where the frame lands in the model input
    struct Placement
    {
        float scale = 1.0F;
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t left = 0;
        uint32_t top = 0;
    };

    bool find_outputs();
    bool place_frame();
    void fit_frame();
    void update_score_threshold();
    void collect(const int8_t* block);
    void suppress();
    void write_output();
    void log_result();

    EthosInferenceNode m_model;
    RcBuffer m_model_input;
    bool m_model_ready = false;
    // The model input's size, and the candidates and outputs found in m_model's output block
    uint32_t m_input_w = 0;
    uint32_t m_input_h = 0;
    uint32_t m_candidates = 0;
    EthosTensorInfo m_score;
    EthosTensorInfo m_corner_a;
    EthosTensorInfo m_corner_b;
    float m_threshold = 0.5F;
    float m_iou = 0.45F;
    int32_t m_score_q_min = 0;
    uint32_t m_max_detections = 20;
    uint32_t m_frame_w = 0;
    uint32_t m_frame_h = 0;
    Placement m_box;
    // A pixel value's quantized input value, and each input column's frame column
    int8_t m_quant[256]{};
    atl::Vector<uint32_t> m_frame_x;
    atl::Vector<Box> m_found;
    atl::Vector<Box> m_kept;
    uint32_t m_inferences = 0;
    uint32_t m_inference_us = 0;
    // Since the last timing log: its uptime and the inference time summed
    int64_t m_period_start_ms = 0;
    uint64_t m_period_inference_us = 0;
};

} // namespace ADI::dxrt
