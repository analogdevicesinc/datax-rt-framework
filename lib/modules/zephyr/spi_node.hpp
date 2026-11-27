/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/drivers/spi.h>

#include "atl/memory.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

constexpr uint32_t kDefaultSpiBufferSize = 1024;
constexpr uint32_t kDefaultSpiFrequency = 1000000;

enum class SPIOperationMode : uint8_t
{
    WRITE = 0,
    READ = 1,
    TRANSCEIVE = 2,
};

struct SPINodeConfig
{
    uint32_t buffer_size;
    SPIOperationMode op_mode;
    bool loopback_enabled;
    bool is_slave;
    struct spi_config spi_cfg;
};

class SPINode : public Node
{
public:
    static constexpr atl::StringView PARAM_FREQUENCY = "frequency";
    static constexpr atl::StringView PARAM_MODE = "mode";
    static constexpr atl::StringView PARAM_OPERATION = "operation";
    static constexpr atl::StringView PARAM_LOOPBACK = "loopback";
    static constexpr atl::StringView PARAM_ROLE = "role";

    SPINode(NodeId id, atl::String name);

    ~SPINode() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;

    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;

    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    void start() override;
    void stop() override;
    void poll() override;
    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

protected:
    int perform_transaction();

private:
    SPINodeConfig m_config;
    const struct device* m_spi_dev = nullptr;
    atl::UniquePtr<uint8_t[]> m_tx_buffer;
    atl::UniquePtr<uint8_t[]> m_rx_buffer;
    uint32_t m_tx_len = 0;
    uint32_t m_rx_len = 0;
    bool m_is_configured = false;
};

} // namespace ADI::dxrt
