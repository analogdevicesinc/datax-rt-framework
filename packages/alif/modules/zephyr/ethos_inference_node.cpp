/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "alif/modules/zephyr/ethos_inference_node.hpp"

#include <string.h>

#include "alif/modules/zephyr/ethos_model.hpp"
#include "alif/modules/zephyr/ethos_ops.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"

// TFLM's headers don't build clean with the framework's warnings
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wextra-semi"
#pragma GCC diagnostic ignored "-Wsuggest-override"
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#include <tensorflow/lite/micro/micro_interpreter.h>
#include <tensorflow/lite/schema/schema_generated.h>
#pragma GCC diagnostic pop

DXRT_LOG_MODULE_REGISTER(ethos_inference_node, DXRT_LOG_LEVEL);

namespace ADI::dxrt {

namespace detail {

    // The interpreter of one model: the Ethos-U operator, plus the reference kernels of the
    // operators Vela leaves to the CPU, as alif_ethos_models()'s CPU_OPS names them
    class EthosRunner
    {
    public:
        explicit EthosRunner(const EthosModel& model) :
            m_interpreter(tflite::GetModel(model.data), m_resolver, model.arena, model.arena_size)
        {
            ethos_add_ops(m_resolver);
        }

        bool init(const EthosModel& model)
        {
            const uint32_t version = tflite::GetModel(model.data)->version();
            if (version != TFLITE_SCHEMA_VERSION) {
                DXRT_LOG_ERR(
                    "'%s': schema %u, TFLM wants %u", model.name, version, TFLITE_SCHEMA_VERSION
                );
                return false;
            }
            if (m_interpreter.AllocateTensors() != kTfLiteOk) {
                DXRT_LOG_ERR(
                    "'%s': AllocateTensors failed (arena %u B)", model.name, model.arena_size
                );
                return false;
            }
            if (m_interpreter.inputs_size() != 1 || m_interpreter.outputs_size() == 0) {
                DXRT_LOG_ERR(
                    "'%s': %u inputs, %u outputs; supported: 1 input, 1 or more outputs",
                    model.name,
                    static_cast<unsigned>(m_interpreter.inputs_size()),
                    static_cast<unsigned>(m_interpreter.outputs_size())
                );
                return false;
            }
            return true;
        }

        TfLiteTensor& input() { return *m_interpreter.input(0); }

        [[nodiscard]] size_t outputs_size() const { return m_interpreter.outputs_size(); }

        TfLiteTensor& output(size_t i) { return *m_interpreter.output(i); }

        [[nodiscard]] size_t arena_used() const { return m_interpreter.arena_used_bytes(); }

        bool invoke() { return m_interpreter.Invoke() == kTfLiteOk; }

    private:
        EthosOpResolver m_resolver;
        tflite::MicroInterpreter m_interpreter;
    };

    namespace {

        bool describe(const TfLiteTensor& t, uint32_t offset, EthosTensorInfo& info)
        {
            if (t.dims == nullptr || t.dims->size < 0
                || static_cast<uint32_t>(t.dims->size) > EthosTensorInfo::MAX_RANK) {
                return false;
            }
            info.offset = offset;
            info.bytes = static_cast<uint32_t>(t.bytes);
            info.rank = static_cast<uint32_t>(t.dims->size);
            for (uint32_t d = 0; d < info.rank; d++) {
                info.dims[d] = static_cast<uint32_t>(t.dims->data[d]);
            }
            info.scale = t.params.scale;
            info.zero_point = t.params.zero_point;
            return true;
        }

        const EthosModel* find_model(atl::StringView name)
        {
            for (size_t i = 0; i < ETHOS_MODEL_COUNT; i++) {
                if (name == ETHOS_MODELS[i].name) {
                    return &ETHOS_MODELS[i];
                }
            }
            return nullptr;
        }

    } // namespace

} // namespace detail

EthosInferenceNode::EthosInferenceNode(NodeId node_id, atl::String name) :
    Node(node_id, atl::move(name))
{
}

EthosInferenceNode::~EthosInferenceNode() = default;

bool EthosInferenceNode::load(atl::Span<const ParameterValue> params)
{
    for (const auto& param : params) {
        if (param.name == PARAM_MODEL) {
            m_model_name = param.value;
        }
    }

    if (m_runner == nullptr) {
        const detail::EthosModel* model = detail::find_model(m_model_name);
        if (model == nullptr) {
            DXRT_LOG_ERR("model '%s' isn't built into this image", m_model_name.c_str());
            return false;
        }
        auto runner = atl::make_unique<detail::EthosRunner>(*model);
        if (runner == nullptr || !runner->init(*model)) {
            return false;
        }
        DXRT_LOG_INF(
            "'%s': arena %u of %u B used",
            model->name,
            static_cast<unsigned>(runner->arena_used()),
            static_cast<unsigned>(model->arena_size)
        );
        m_runner = atl::move(runner);
    }

    if (!detail::describe(m_runner->input(), 0, m_input_info)) {
        DXRT_LOG_ERR("'%s': input of rank > %u", m_model_name.c_str(), EthosTensorInfo::MAX_RANK);
        return false;
    }
    // The outputs one after the other in the output block
    m_outputs.clear();
    size_t out_bytes = 0;
    for (size_t i = 0; i < m_runner->outputs_size(); i++) {
        EthosTensorInfo info;
        if (!detail::describe(m_runner->output(i), static_cast<uint32_t>(out_bytes), info)) {
            DXRT_LOG_ERR(
                "'%s': output %u of rank > %u",
                m_model_name.c_str(),
                static_cast<unsigned>(i),
                EthosTensorInfo::MAX_RANK
            );
            return false;
        }
        out_bytes += info.bytes;
        m_outputs.push_back(info);
    }
    return true;
}

bool EthosInferenceNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_input = atl::move(input);
    if (!load(params)) {
        return false;
    }
    const size_t in_bytes = m_input_info.bytes;
    size_t out_bytes = 0;
    for (const EthosTensorInfo& info : m_outputs) {
        out_bytes += info.bytes;
    }
    if (m_input == nullptr || m_input->size() < in_bytes) {
        DXRT_LOG_ERR(
            "input buffer too small for '%s': have %u B, need %u B",
            m_model_name.c_str(),
            m_input == nullptr ? 0U : static_cast<unsigned>(m_input->size()),
            static_cast<unsigned>(in_bytes)
        );
        return false;
    }
    m_output = atl::make_rc<Buffer>(BufferConfig::interleaved<int8_t>(out_bytes));
    if (m_output == nullptr) {
        DXRT_LOG_ERR("failed to allocate %u B output buffer", static_cast<unsigned>(out_bytes));
        return false;
    }

    m_inferences = 0;
    DXRT_LOG_INF(
        "configured '%s': input %u B, output %u B (%u tensors)",
        m_model_name.c_str(),
        static_cast<unsigned>(in_bytes),
        static_cast<unsigned>(out_bytes),
        static_cast<unsigned>(m_outputs.size())
    );
    return true;
}

void EthosInferenceNode::poll()
{
    if (m_runner == nullptr || m_input == nullptr || m_output == nullptr) {
        return;
    }
    if (!m_input->is_filled() || m_output->is_filled()) {
        return;
    }

    // Every inference: the arena plan may reuse the input tensor's bytes for intermediate results
    TfLiteTensor& in = m_runner->input();
    memcpy(in.data.raw, m_input->data(), in.bytes);
    m_input->mark_empty();

    if (!m_runner->invoke()) {
        DXRT_LOG_ERR("inference %u failed", static_cast<unsigned>(m_inferences));
        return;
    }
    auto* out = m_output->data();
    for (size_t i = 0; i < m_outputs.size(); i++) {
        memcpy(out + m_outputs[i].offset, m_runner->output(i).data.raw, m_outputs[i].bytes);
    }
    m_inferences++;

    if (m_inferences == 1) {
        DXRT_LOG_INF(
            "'%s' inference %u done", m_model_name.c_str(), static_cast<unsigned>(m_inferences)
        );
    } else {
        DXRT_LOG_DBG(
            "'%s' inference %u done", m_model_name.c_str(), static_cast<unsigned>(m_inferences)
        );
    }
    m_output->mark_filled();
}

} // namespace ADI::dxrt
