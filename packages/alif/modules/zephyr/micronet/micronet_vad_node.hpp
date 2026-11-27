/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "core/node.hpp"
#include "micronet_classifier.hpp"

namespace ADI::dxrt {

// Speech gate built on a MicroNet keyword spotter (there's no open VAD model for the U55). Each
// input block that completes an MFCC frame classifies the last second. Output: the top class
// (index into MICRONET_LABELS) and the window's peak in dBFS, as two int8s, for VadControlNode.
class MicroNetVadNode : public Node
{
public:
    static constexpr uint32_t OUTPUT_SIZE = 2;

    MicroNetVadNode(NodeId id, atl::String name) : Node(id, atl::move(name)), m_classifier(id) {}

    ~MicroNetVadNode() override = default;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void poll() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override
    {
        return MicroNetClassifier::PARAMS;
    }

private:
    MicroNetClassifier m_classifier;
};

} // namespace ADI::dxrt
