/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/memory.hpp"
#include "atl/span.hpp"
#include "atl/string.hpp"
#include "atl/vector.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

namespace detail {
    class EthosRunner;
} // namespace detail

// One int8 tensor of a model: its shape and quantization, and for an output where its bytes are
// in the node's output block
struct EthosTensorInfo
{
    static constexpr uint32_t MAX_RANK = 4;

    uint32_t offset = 0;
    uint32_t bytes = 0;
    uint32_t rank = 0;
    uint32_t dims[MAX_RANK] = {};
    float scale = 1.0F;
    int32_t zero_point = 0;

    // The real value of a quantized element
    [[nodiscard]] float real(int8_t q) const
    {
        return scale * static_cast<float>(static_cast<int32_t>(q) - zero_point);
    }
};

// Runs a Vela-compiled int8 TFLite model on this core's Ethos-U NPU (TFLM with the Ethos-U
// operator; the few operators Vela leaves to the CPU run on TFLM's reference kernels). "model"
// names one of the models alif_ethos_models() built into the image. Each input block fills the
// model's input tensor; each inference fills one output block.
class EthosInferenceNode : public Node
{
public:
    static constexpr atl::StringView PARAM_MODEL = "model";

    EthosInferenceNode(NodeId node_id, atl::String name);
    ~EthosInferenceNode() override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    // The first half of configure(), for a node that owns this one: loads the model ("model")
    // and reads its tensors, so input_info() and outputs() are set before the input buffer exists
    bool load(atl::Span<const ParameterValue> params);

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        static constexpr DynamicParameter params[] = {{.name = PARAM_MODEL}};
        return params;
    }

    // After a successful load() or configure(): the model's input tensor (offset 0), and its
    // outputs with their place in the output block
    [[nodiscard]] const EthosTensorInfo& input_info() const { return m_input_info; }

    [[nodiscard]] atl::Span<const EthosTensorInfo> outputs() const
    {
        return {m_outputs.data(), m_outputs.size()};
    }

private:
    atl::UniquePtr<detail::EthosRunner> m_runner;
    EthosTensorInfo m_input_info;
    atl::Vector<EthosTensorInfo> m_outputs;
    atl::String m_model_name;
    uint32_t m_inferences{0};
};

} // namespace ADI::dxrt
