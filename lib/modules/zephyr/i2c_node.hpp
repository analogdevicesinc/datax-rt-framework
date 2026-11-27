/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#pragma once

#include <zephyr/drivers/i2c.h>

#include "atl/memory.hpp"
#include "atl/string.hpp"
#include "core/node.hpp"

namespace ADI::dxrt {

enum class I2COperationMode : uint8_t
{
    READ = 0,
    WRITE = 1,
};

enum class I2CRole : uint8_t
{
    CONTROLLER = 0,
    TARGET = 1,
};

struct I2CNodeConfig
{
    uint16_t target_addr{0x00};
    uint32_t bus_speed{I2C_SPEED_FAST};
    uint16_t reg_addr{0x00};
    uint8_t reg_addr_size{1};
    uint16_t transfer_size{1};
    uint8_t num_channels{1};
    bool has_reg_addr{false};
    bool addr_10bit{false};
    I2COperationMode op_mode{I2COperationMode::READ};
    I2CRole role{I2CRole::CONTROLLER};
};

class I2CNode final : public Node
{

public:
    static constexpr atl::StringView PARAM_TARGET_ADDR = "target_addr";
    static constexpr atl::StringView PARAM_BUS_SPEED = "bus_speed";
    static constexpr atl::StringView PARAM_REG_ADDR = "reg_addr";
    static constexpr atl::StringView PARAM_REG_ADDR_SIZE = "reg_addr_size";
    static constexpr atl::StringView PARAM_TRANSFER_SIZE = "transfer_size";
    static constexpr atl::StringView PARAM_NUM_CHANNELS = "num_channels";
    static constexpr atl::StringView PARAM_OPERATION = "operation";
    static constexpr atl::StringView PARAM_ROLE = "role";
    static constexpr atl::StringView PARAM_LAST_STATUS = "last_status";

    I2CNode(NodeId id, atl::String name);

    ~I2CNode() override;

    [[nodiscard]] atl::Span<const DynamicParameter> get_params() const override;

    [[nodiscard]] atl::String get_param(atl::StringView name, ChannelIndex ch_index) const override;

    void set_param(
        atl::StringView name,
        atl::StringView value,
        atl::Option<ChannelIndex> ch_index
    ) override;

    bool configure(RcBuffer input, atl::Span<const ParameterValue> params) override;

    void start() override;

    void stop() override;

    void pause() override;

    void resume() override;

    void poll() override;

private:
    int do_i2c_read(uint8_t* buf, uint16_t len);
    int do_i2c_write(const uint8_t* buf, uint16_t len);
    int try_bus_recovery();
    uint32_t map_bus_speed(atl::StringView speed_str);

    I2CNodeConfig m_config;
    const struct device* m_i2c_dev{nullptr};
#ifdef CONFIG_I2C_TARGET
    struct i2c_target_config m_target_cfg{};
    bool m_is_target_registered{false};
#endif
    bool m_is_configured{false};
    bool m_is_running{false};
    int m_last_status{0};
    uint8_t m_error_count{0};
};

} // namespace ADI::dxrt
