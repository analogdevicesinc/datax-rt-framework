/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <stdint.h>

#include "atl/string.hpp"
#include "atl/type_traits.hpp"
#include "core/buffer.hpp"
#include "core/logging.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

struct AlgorithmParameter
{
    const char* name;
    void* value_ptr;
};

struct AlgorithmDescriptor
{
    void (*initialize)();
    void (*step)();
    void (*terminate)();
    void* ext_inputs;
    void* ext_outputs;
    uint32_t num_inputs;
    uint32_t num_outputs;
    uint32_t element_size;
    // Elements consumed per input channel per step(); ext_inputs points to num_inputs * in_block
    // elements.
    uint32_t in_block{1};
    // Elements produced per output channel per step(); ext_outputs points to num_outputs *
    // out_block elements.
    uint32_t out_block{1};
    const AlgorithmParameter* params;
    uint32_t num_params;
};

template<typename T>
class ExternalNode : public Node
{
    static_assert(atl::is_arithmetic_v<T>, "ExternalNode: T must be an arithmetic type");

public:
    ExternalNode(NodeId id, atl::String name, const AlgorithmDescriptor& desc);
    ~ExternalNode() override = default;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;
    void start() override;
    void poll() override;
    void stop() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;
    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;
    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

private:
    DXRT_LOG_MODULE_USE(ExternalNode);

    AlgorithmDescriptor m_desc{};
    atl::Vector<DynamicParameter> m_dynamic_params;
    uint32_t m_calls{0};
};

template<typename T>
ExternalNode<T>::ExternalNode(NodeId id, atl::String name, const AlgorithmDescriptor& desc) :
    Node(id, atl::move(name))
{
    m_desc = desc;
    for (uint32_t i = 0; i < desc.num_params; i++) {
        m_dynamic_params.push_back({.name = desc.params[i].name});
    }
    DXRT_LOG_INF(
        "Descriptor set: %s (id=%lu, inputs=%u, outputs=%u, elem_size=%u, params=%u)",
        m_name.c_str(),
        static_cast<unsigned long>(m_id),
        desc.num_inputs,
        desc.num_outputs,
        desc.element_size,
        desc.num_params
    );
}

template<typename T>
bool ExternalNode<T>::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    m_calls = 0;
    m_input = atl::move(input);

    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    const uint32_t n_samples = m_input->elements_per_channel();

    if (m_desc.element_size != sizeof(T)) {
        DXRT_LOG_ERR(
            "%s: descriptor element_size %u does not match ExternalNode<T> (%u)",
            m_name.c_str(),
            m_desc.element_size,
            static_cast<uint32_t>(sizeof(T))
        );
        return false;
    }

    if (m_desc.num_inputs == 0 || m_desc.num_outputs == 0) {
        DXRT_LOG_ERR(
            "%s: channel counts must be non-zero (inputs=%u outputs=%u)",
            m_name.c_str(),
            m_desc.num_inputs,
            m_desc.num_outputs
        );
        return false;
    }

    if (m_desc.num_inputs > m_input->channels()) {
        DXRT_LOG_ERR(
            "%s: descriptor claims %u input channels, upstream buffer has %u",
            m_name.c_str(),
            m_desc.num_inputs,
            m_input->channels()
        );
        return false;
    }

    if (m_desc.in_block == 0 || m_desc.out_block == 0) {
        DXRT_LOG_ERR(
            "%s: block sizes must be non-zero (in_block=%u out_block=%u)",
            m_name.c_str(),
            m_desc.in_block,
            m_desc.out_block
        );
        return false;
    }

    if (n_samples % m_desc.in_block != 0) {
        DXRT_LOG_ERR(
            "%s: input %u not divisible by in_block %u", m_name.c_str(), n_samples, m_desc.in_block
        );
        return false;
    }

    const uint32_t calls = n_samples / m_desc.in_block;

    uint32_t max_calls = UINT32_MAX / static_cast<uint32_t>(sizeof(T));
    max_calls /= m_desc.num_outputs;
    max_calls /= m_desc.out_block;

    if (calls > max_calls) {
        DXRT_LOG_ERR(
            "%s: output geometry exceeds the 32-bit buffer size limit "
            "(calls=%u out_block=%u channels=%u elem_size=%u)",
            m_name.c_str(),
            calls,
            m_desc.out_block,
            m_desc.num_outputs,
            static_cast<uint32_t>(sizeof(T))
        );
        return false;
    }

    auto out_cfg = BufferConfig::deinterleaved<T>(calls * m_desc.out_block, m_desc.num_outputs);
    m_output = atl::make_rc<Buffer>(out_cfg);
    m_calls = calls;
    return true;
}

template<typename T>
atl::Span<const DynamicParameter> ExternalNode<T>::get_params() const
{
    return {m_dynamic_params.data(), m_dynamic_params.size()};
}

template<typename T>
atl::String ExternalNode<T>::get_param(atl::StringView name, ChannelIndex /*ch_index*/) const
{
    for (uint32_t i = 0; i < m_desc.num_params; i++) {
        if (name == m_desc.params[i].name) {
            return atl::String::from(*static_cast<T*>(m_desc.params[i].value_ptr));
        }
    }
    return {};
}

template<typename T>
void ExternalNode<T>::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> /*ch_index*/
)
{
    for (uint32_t i = 0; i < m_desc.num_params; i++) {
        if (name == m_desc.params[i].name) {
            auto parsed = value.parse<T>();
            if (parsed.is_some()) {
                *static_cast<T*>(m_desc.params[i].value_ptr) = parsed.get_unsafe();
                DXRT_LOG_INF(
                    "%s: set %s = %.*s",
                    m_name.c_str(),
                    m_desc.params[i].name,
                    static_cast<int>(value.size()),
                    value.data()
                );
            }
            return;
        }
    }
}

template<typename T>
void ExternalNode<T>::start()
{
    if (m_desc.initialize != nullptr) {
        m_desc.initialize();
    }
    Node::start();
}

template<typename T>
void ExternalNode<T>::stop()
{
    if (m_desc.terminate != nullptr) {
        m_desc.terminate();
    }
    Node::stop();
}

template<typename T>
void ExternalNode<T>::poll()
{
    if (m_input == nullptr || m_output == nullptr || m_calls == 0) {
        return;
    }

    if (m_input->is_empty() || m_output->is_filled()) {
        return;
    }

    const uint32_t in_block = m_desc.in_block;
    const uint32_t out_block = m_desc.out_block;
    auto ext_in = static_cast<T*>(m_desc.ext_inputs);
    auto ext_out = static_cast<T*>(m_desc.ext_outputs);

    for (uint32_t call = 0; call < m_calls; call++) {
        const size_t in_base = static_cast<size_t>(call) * in_block;
        const size_t out_base = static_cast<size_t>(call) * out_block;

        for (uint32_t ch = 0; ch < m_desc.num_inputs; ch++) {
            auto it = m_input->channel_begin<T>(ch);
            T* dst = ext_in + static_cast<size_t>(ch) * in_block;
            for (uint32_t i = 0; i < in_block; i++) {
                dst[i] = it[in_base + i];
            }
        }

        m_desc.step();

        for (uint32_t ch = 0; ch < m_desc.num_outputs; ch++) {
            auto it = m_output->channel_begin<T>(ch);
            const T* src = ext_out + static_cast<size_t>(ch) * out_block;
            for (uint32_t o = 0; o < out_block; o++) {
                it[out_base + o] = src[o];
            }
        }

        if (call == 0) {
            for (uint32_t o = 0; o < (out_block < 10 ? out_block : 10); o++) {
                DXRT_LOG_DBG(
                    "out[%u] = %.6f", o, static_cast<double>(m_output->channel_begin<T>(0)[o])
                );
            }
        }
    }

    m_input->mark_empty();
    m_output->mark_filled();
}

} // namespace ADI::dxrt
