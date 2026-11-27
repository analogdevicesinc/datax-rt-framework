/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "alif/modules/zephyr/person/person_detect_node.hpp"

#include <string.h>
#include <zephyr/kernel.h>

#include "alif/modules/rgb8.hpp"
#include "atl/algorithm.hpp"
#include "atl/utility.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(person_detect_node, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace {

    float area(float x1, float y1, float x2, float y2)
    {
        return atl::max(x2 - x1, 0.0F) * atl::max(y2 - y1, 0.0F);
    }

} // namespace

PersonDetectNode::PersonDetectNode(NodeId id, atl::String name) :
    Node(id, atl::move(name)),
    m_model(id, "PERSON_MODEL")
{
}

PersonDetectNode::~PersonDetectNode() = default;

// By shape: [1, N, 1] is the scores, the two [1, N, 2] the corners. Either corner output may hold
// the top-left corner: the boxes take the minimum and maximum of the two.
bool PersonDetectNode::find_outputs()
{
    const EthosTensorInfo& in = m_model.input_info();
    if (in.rank != 4 || in.dims[0] != 1 || in.dims[3] != 3
        || in.bytes != in.dims[1] * in.dims[2] * 3 || in.scale <= 0.0F) {
        DXRT_LOG_ERR("the model input isn't int8 [1, H, W, 3]");
        return false;
    }
    m_input_h = in.dims[1];
    m_input_w = in.dims[2];

    const auto outputs = m_model.outputs();
    if (outputs.size() != 3) {
        DXRT_LOG_ERR(
            "%u model outputs; a person detector has 3", static_cast<unsigned>(outputs.size())
        );
        return false;
    }
    bool have_a = false;
    bool have_b = false;
    bool have_score = false;
    m_candidates = 0;
    for (size_t i = 0; i < outputs.size(); i++) {
        const EthosTensorInfo& t = outputs[i];
        if (t.rank != 3 || t.dims[0] != 1 || (m_candidates != 0 && t.dims[1] != m_candidates)
            || t.bytes != t.dims[1] * t.dims[2]) {
            DXRT_LOG_ERR(
                "model output %u isn't int8 [1, N, k] like the others", static_cast<unsigned>(i)
            );
            return false;
        }
        m_candidates = t.dims[1];
        DXRT_LOG_INF(
            "  output %u: [1, %u, %u], scale %f, zero point %d",
            static_cast<unsigned>(i),
            t.dims[1],
            t.dims[2],
            static_cast<double>(t.scale),
            static_cast<int>(t.zero_point)
        );
        if (t.dims[2] == 1 && !have_score) {
            m_score = t;
            have_score = true;
        } else if (t.dims[2] == 2 && !have_a) {
            m_corner_a = t;
            have_a = true;
        } else if (t.dims[2] == 2 && !have_b) {
            m_corner_b = t;
            have_b = true;
        }
    }
    if (!have_a || !have_b || !have_score || m_score.scale <= 0.0F) {
        DXRT_LOG_ERR("expected two [1, N, 2] corner and one [1, N, 1] score outputs");
        return false;
    }
    return true;
}

void PersonDetectNode::update_score_threshold()
{
    if (!m_model_ready) {
        return;
    }
    // The smallest quantized score at or above the threshold
    const float q = m_threshold / m_score.scale + static_cast<float>(m_score.zero_point);
    auto q_min = static_cast<int32_t>(q);
    if (static_cast<float>(q_min) < q) {
        q_min++;
    }
    m_score_q_min = atl::clamp<int32_t>(q_min, -128, 128);
}

// Scaled to fit, aspect ratio kept, and centred
bool PersonDetectNode::place_frame()
{
    const float sx = static_cast<float>(m_input_w) / static_cast<float>(m_frame_w);
    const float sy = static_cast<float>(m_input_h) / static_cast<float>(m_frame_h);
    m_box.scale = atl::min(sx, sy);
    m_box.width = atl::min(
        m_input_w, static_cast<uint32_t>(static_cast<float>(m_frame_w) * m_box.scale + 0.5F)
    );
    m_box.height = atl::min(
        m_input_h, static_cast<uint32_t>(static_cast<float>(m_frame_h) * m_box.scale + 0.5F)
    );
    m_box.left = (m_input_w - m_box.width) / 2;
    m_box.top = (m_input_h - m_box.height) / 2;
    if (m_box.width == 0 || m_box.height == 0) {
        return false;
    }

    const EthosTensorInfo& in = m_model.input_info();
    for (uint32_t v = 0; v < 256; v++) {
        const float q = static_cast<float>(v) / 255.0F / in.scale;
        const int32_t rounded = static_cast<int32_t>(q + 0.5F) + in.zero_point;
        m_quant[v] = static_cast<int8_t>(atl::clamp<int32_t>(rounded, -128, 127));
    }
    // The frame pixel under each input pixel's centre
    m_frame_x.resize(m_box.width);
    for (uint32_t x = 0; x < m_box.width; x++) {
        m_frame_x[x] = atl::min((2 * x + 1) * m_frame_w / (2 * m_box.width), m_frame_w - 1);
    }
    return true;
}

// The frame into its place in the model input, R, G, B per pixel; the padding stays as configure()
// wrote it
void PersonDetectNode::fit_frame()
{
    auto* out = reinterpret_cast<int8_t*>(m_model_input->data());
    for (uint32_t y = 0; y < m_box.height; y++) {
        const uint32_t frame_y =
            atl::min((2 * y + 1) * m_frame_h / (2 * m_box.height), m_frame_h - 1);
        const Rgb8* row = m_input->channel_data<Rgb8>(frame_y);
        int8_t* px = out + ((m_box.top + y) * m_input_w + m_box.left) * 3;
        for (const uint32_t x : m_frame_x) {
            const Rgb8 p = row[x];
            *px++ = m_quant[p.r];
            *px++ = m_quant[p.g];
            *px++ = m_quant[p.b];
        }
    }
}

bool PersonDetectNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    for (const auto& p : params) {
        if (p.name == PARAM_THRESHOLD) {
            m_threshold = p.value.parse<float>().get_or(m_threshold);
        } else if (p.name == PARAM_IOU) {
            m_iou = p.value.parse<float>().get_or(m_iou);
        } else if (p.name == PARAM_MAX_DETECTIONS) {
            m_max_detections = p.value.parse<uint32_t>().get_or(m_max_detections);
        }
    }
    m_input = atl::move(input);
    m_output = nullptr;
    m_model_ready = false;
    if (m_max_detections == 0) {
        DXRT_LOG_ERR("max_detections must be at least 1");
        return false;
    }
    if (m_input == nullptr || m_input->layout() != BufferLayout::Deinterleaved
        || m_input->get_cfg().element_size != sizeof(Rgb8)) {
        DXRT_LOG_ERR("the input must be an RGB frame (BayerBinNode's rgb format)");
        return false;
    }
    m_frame_w = m_input->elements_per_channel();
    m_frame_h = m_input->channels();

    // The model ("model") runs in m_model, on m_model_input: its size comes from the model
    if (!m_model.load(params) || !find_outputs() || !place_frame()) {
        return false;
    }
    m_model_input =
        atl::make_rc<Buffer>(BufferConfig::interleaved<int8_t>(m_input_w * m_input_h, 3));
    if (m_model_input == nullptr || !m_model.configure(m_model_input, params)) {
        return false;
    }
    // The padding, black, once: fit_frame() writes only the frame's area
    memset(m_model_input->data(), m_quant[0], m_model_input->size());
    DXRT_LOG_INF(
        "%ux%u frame into the %ux%u input at %ux%u+%u+%u, %u candidates",
        m_frame_w,
        m_frame_h,
        m_input_w,
        m_input_h,
        m_box.width,
        m_box.height,
        m_box.left,
        m_box.top,
        m_candidates
    );

    m_model_ready = true;
    update_score_threshold();
    m_found.clear();
    m_found.reserve(m_candidates);
    m_kept.clear();
    m_kept.reserve(m_max_detections);
    m_inferences = 0;

    m_output =
        atl::make_rc<Buffer>(BufferConfig::interleaved<uint16_t>(1 + m_max_detections * FIELDS));
    return m_output != nullptr;
}

// block: m_model's output block, the three outputs at their offsets
void PersonDetectNode::collect(const int8_t* block)
{
    const int8_t* score = block + m_score.offset;
    const int8_t* a = block + m_corner_a.offset;
    const int8_t* b = block + m_corner_b.offset;
    m_found.clear();
    for (uint32_t i = 0; i < m_candidates; i++) {
        if (static_cast<int32_t>(score[i]) < m_score_q_min) {
            continue;
        }
        const float ax = m_corner_a.real(a[2 * i]);
        const float ay = m_corner_a.real(a[2 * i + 1]);
        const float bx = m_corner_b.real(b[2 * i]);
        const float by = m_corner_b.real(b[2 * i + 1]);
        m_found.push_back({
            .x1 = atl::min(ax, bx),
            .y1 = atl::min(ay, by),
            .x2 = atl::max(ax, bx),
            .y2 = atl::max(ay, by),
            .score = score[i],
        });
        // Insertion sort, best first: few candidates clear the threshold
        for (size_t j = m_found.size() - 1; j > 0 && m_found[j - 1].score < m_found[j].score; j--) {
            atl::swap(m_found[j - 1], m_found[j]);
        }
    }
}

void PersonDetectNode::suppress()
{
    m_kept.clear();
    for (const Box& box : m_found) {
        if (m_kept.size() >= m_max_detections) {
            break;
        }
        const float box_area = area(box.x1, box.y1, box.x2, box.y2);
        bool overlaps = false;
        for (const Box& kept : m_kept) {
            const float inter = area(
                atl::max(box.x1, kept.x1),
                atl::max(box.y1, kept.y1),
                atl::min(box.x2, kept.x2),
                atl::min(box.y2, kept.y2)
            );
            const float uni = box_area + area(kept.x1, kept.y1, kept.x2, kept.y2) - inter;
            if (uni > 0.0F && inter > m_iou * uni) {
                overlaps = true;
                break;
            }
        }
        if (!overlaps) {
            m_kept.push_back(box);
        }
    }
}

void PersonDetectNode::write_output()
{
    auto* out = reinterpret_cast<uint16_t*>(m_output->data());
    const auto max_x = static_cast<float>(m_frame_w - 1);
    const auto max_y = static_cast<float>(m_frame_h - 1);
    // A model input coordinate in frame pixels
    const auto to_frame_x = [this](float x) {
        return (x - static_cast<float>(m_box.left)) / m_box.scale;
    };
    const auto to_frame_y = [this](float y) {
        return (y - static_cast<float>(m_box.top)) / m_box.scale;
    };
    const auto to_u16 = [](float v, float hi) {
        return static_cast<uint16_t>(atl::clamp(v, 0.0F, hi) + 0.5F);
    };
    out[0] = static_cast<uint16_t>(m_kept.size());
    uint16_t* slot = out + 1;
    for (const Box& box : m_kept) {
        slot[0] = to_u16(to_frame_x(box.x1), max_x);
        slot[1] = to_u16(to_frame_y(box.y1), max_y);
        slot[2] = to_u16(to_frame_x(box.x2), max_x);
        slot[3] = to_u16(to_frame_y(box.y2), max_y);
        slot[4] = to_u16(m_score.real(box.score) * 1000.0F, 1000.0F);
        slot += FIELDS;
    }
    for (uint16_t* end = out + 1 + m_max_detections * FIELDS; slot < end; slot++) {
        *slot = 0;
    }
}

void PersonDetectNode::log_result()
{
    // The boxes are the next node's to report; this logs the NPU's time and the chain's pace
    m_period_inference_us += m_inference_us;
    const int64_t now_ms = k_uptime_get();
    if (m_inferences == 1) {
        DXRT_LOG_INF("first inference: %u us", static_cast<unsigned>(m_inference_us));
        m_period_start_ms = now_ms;
        m_period_inference_us = 0;
        return;
    }
    if ((m_inferences - 1) % TIMING_EVERY != 0) {
        return;
    }
    const auto elapsed_ms = static_cast<uint32_t>(now_ms - m_period_start_ms);
    const uint32_t frame_ms = elapsed_ms / TIMING_EVERY;
    const auto npu_us = static_cast<uint32_t>(m_period_inference_us / TIMING_EVERY);
    DXRT_LOG_INF(
        "inference %u: %u.%u frames/s, %u ms per frame, %u us of it the inference",
        static_cast<unsigned>(m_inferences),
        static_cast<unsigned>(elapsed_ms == 0 ? 0 : TIMING_EVERY * 1000U / elapsed_ms),
        static_cast<unsigned>(elapsed_ms == 0 ? 0 : TIMING_EVERY * 10000U / elapsed_ms % 10),
        static_cast<unsigned>(frame_ms),
        static_cast<unsigned>(npu_us)
    );
    m_period_start_ms = now_ms;
    m_period_inference_us = 0;
}

void PersonDetectNode::poll()
{
    if (!m_model_ready || m_output->is_filled()) {
        return;
    }
    if (!m_model_input->is_filled()) {
        if (!m_input->is_filled()) {
            return;
        }
        fit_frame();
        m_input->mark_empty();
        m_model_input->mark_filled();
    }

    // m_model takes the model input and fills its output block, unless the inference fails
    RcBuffer result = m_model.get_output();
    const uint32_t start = k_cycle_get_32();
    m_model.poll();
    m_inference_us = k_cyc_to_us_floor32(k_cycle_get_32() - start);
    if (m_model_input->is_filled()) {
        // Not taken: m_model's output block was still full
        return;
    }
    m_inferences++;

    const bool ok = result->is_filled();
    if (ok) {
        collect(reinterpret_cast<const int8_t*>(result->data()));
        result->mark_empty();
        suppress();
    } else {
        m_found.clear();
        m_kept.clear();
    }
    // A failed inference still gives a block, empty, so the blocks stay one per frame
    write_output();
    if (ok) {
        log_result();
    }
    m_output->mark_filled();
}

atl::String PersonDetectNode::get_param(atl::StringView name, ChannelIndex /*ch_index*/) const
{
    if (name == PARAM_THRESHOLD) {
        return atl::String::from(m_threshold);
    }
    if (name == PARAM_IOU) {
        return atl::String::from(m_iou);
    }
    return {};
}

void PersonDetectNode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> /*ch_index*/
)
{
    if (name == PARAM_THRESHOLD) {
        m_threshold = value.parse<float>().get_or(m_threshold);
        update_score_threshold();
    } else if (name == PARAM_IOU) {
        m_iou = value.parse<float>().get_or(m_iou);
    }
}

} // namespace ADI::dxrt
