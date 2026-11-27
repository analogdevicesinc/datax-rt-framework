/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/i2c_node.hpp"

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(dxrt_i2c_node, DXRT_LOG_LEVEL);

#undef DT_DRV_COMPAT
#define DT_DRV_COMPAT adi_dxrt_i2c_config

struct dxrt_i2c_dt_config
{
    uint32_t node_id;
    const char* i2c_bus;
    uint16_t target_addr;
    const char* bus_speed;
    uint32_t reg_addr;
    bool has_reg_addr;
    uint8_t reg_addr_size;
    uint16_t transfer_size;
    uint8_t num_channels;
    const char* operation;
    const char* role;
    bool addr_10bit;
};

#define DXRT_I2C_DT_ENTRY(inst) \
    { \
        .node_id = DT_INST_PROP(inst, node_id), \
        .i2c_bus = DT_INST_PROP(inst, i2c_bus), \
        .target_addr = (uint16_t) DT_INST_PROP(inst, target_addr), \
        .bus_speed = DT_INST_PROP_OR(inst, bus_speed, "fast"), \
        .reg_addr = DT_INST_PROP_OR(inst, reg_addr, 0), \
        .has_reg_addr = DT_INST_NODE_HAS_PROP(inst, reg_addr), \
        .reg_addr_size = (uint8_t) DT_INST_PROP_OR(inst, reg_addr_size, 1), \
        .transfer_size = (uint16_t) DT_INST_PROP_OR(inst, transfer_size, 1), \
        .num_channels = (uint8_t) DT_INST_PROP_OR(inst, num_channels, 1), \
        .operation = DT_INST_PROP_OR(inst, operation, "read"), \
        .role = DT_INST_PROP_OR(inst, role, "controller"), \
        .addr_10bit = DT_INST_PROP_OR(inst, addr_10bit, false), \
    },

static const struct dxrt_i2c_dt_config dxrt_i2c_configs[] = {
    DT_INST_FOREACH_STATUS_OKAY(DXRT_I2C_DT_ENTRY)
};

static const struct device* get_i2c_device(const char* bus_name)
{
    if (strcmp(bus_name, "i2c1") == 0) {
        return DEVICE_DT_GET_OR_NULL(DT_NODELABEL(i2c1));
    }
    return DEVICE_DT_GET_OR_NULL(DT_NODELABEL(i2c0));
}

using namespace ADI::dxrt;

uint32_t I2CNode::map_bus_speed(atl::StringView speed_str)
{
    if (speed_str == "standard") {
        return I2C_SPEED_STANDARD;
    }
    if (speed_str == "fast-plus") {
        return I2C_SPEED_FAST_PLUS;
    }
    return I2C_SPEED_FAST;
}

static I2COperationMode map_op_mode(atl::StringView mode_str)
{
    if (mode_str == "write") {
        return I2COperationMode::WRITE;
    }
    return I2COperationMode::READ;
}

static I2CRole map_role(atl::StringView role_str)
{
    if (role_str == "target") {
        return I2CRole::TARGET;
    }
    return I2CRole::CONTROLLER;
}

I2CNode::I2CNode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    const struct dxrt_i2c_dt_config* dt_cfg = nullptr;
    for (const auto& config : dxrt_i2c_configs) {
        if (config.node_id == id) {
            dt_cfg = &config;
            break;
        }
    }

    if (dt_cfg != nullptr) {
        m_i2c_dev = get_i2c_device(dt_cfg->i2c_bus);
        m_config.target_addr = dt_cfg->target_addr;
        m_config.bus_speed = map_bus_speed(dt_cfg->bus_speed);
        m_config.reg_addr = dt_cfg->reg_addr;
        m_config.has_reg_addr = dt_cfg->has_reg_addr;
        m_config.reg_addr_size = dt_cfg->reg_addr_size;
        m_config.transfer_size = dt_cfg->transfer_size;
        m_config.num_channels = dt_cfg->num_channels;
        m_config.op_mode = map_op_mode(dt_cfg->operation);
        m_config.role = map_role(dt_cfg->role);
        m_config.addr_10bit = dt_cfg->addr_10bit;
    } else {
        DXRT_LOG_WRN("No DT config with node-id=%lu, using defaults", (unsigned long) id);
    }

    DXRT_LOG_INF(
        "I2CNode created: role=%s, addr=0x%02x, transfer_size=%d",
        m_config.role == I2CRole::CONTROLLER ? "controller" : "target",
        m_config.target_addr,
        m_config.transfer_size
    );
}

I2CNode::~I2CNode()
{
    I2CNode::stop();
}

atl::Span<const DynamicParameter> I2CNode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_TARGET_ADDR},
        {.name = PARAM_BUS_SPEED},
        {.name = PARAM_REG_ADDR},
        {.name = PARAM_REG_ADDR_SIZE},
        {.name = PARAM_TRANSFER_SIZE},
        {.name = PARAM_NUM_CHANNELS},
        {.name = PARAM_OPERATION},
        {.name = PARAM_ROLE},
        {.name = PARAM_LAST_STATUS},
    };

    return params;
}

atl::String I2CNode::get_param(atl::StringView name, ChannelIndex /*ch_index*/) const
{
    if (name == PARAM_TARGET_ADDR) {
        return atl::String::from(static_cast<int32_t>(m_config.target_addr));
    }
    if (name == PARAM_BUS_SPEED) {
        return atl::String::from(static_cast<int32_t>(m_config.bus_speed));
    }
    if (name == PARAM_REG_ADDR) {
        return atl::String::from(static_cast<int32_t>(m_config.reg_addr));
    }
    if (name == PARAM_REG_ADDR_SIZE) {
        return atl::String::from(static_cast<int32_t>(m_config.reg_addr_size));
    }
    if (name == PARAM_TRANSFER_SIZE) {
        return atl::String::from(static_cast<int32_t>(m_config.transfer_size));
    }
    if (name == PARAM_NUM_CHANNELS) {
        return atl::String::from(static_cast<int32_t>(m_config.num_channels));
    }
    if (name == PARAM_OPERATION) {
        switch (m_config.op_mode) {
            case I2COperationMode::READ: return "read";
            case I2COperationMode::WRITE: return "write";
        }
        return "read";
    }
    if (name == PARAM_ROLE) {
        return m_config.role == I2CRole::CONTROLLER ? "controller" : "target";
    }
    if (name == PARAM_LAST_STATUS) {
        return atl::String::from(static_cast<int32_t>(m_last_status));
    }

    return {};
}

void I2CNode::
    set_param(atl::StringView name, atl::StringView value, atl::Option<ChannelIndex> /*ch_index*/)
{
    if (name == PARAM_TARGET_ADDR) {
        auto parsed = value.parse<uint16_t>();
        if (parsed.is_some()) {
            m_config.target_addr = parsed.get_unsafe();
        }
    } else if (name == PARAM_BUS_SPEED) {
        m_config.bus_speed = map_bus_speed(value);
    } else if (name == PARAM_REG_ADDR) {
        auto parsed = value.parse<uint16_t>();
        if (parsed.is_some()) {
            m_config.reg_addr = parsed.get_unsafe();
            m_config.has_reg_addr = true;
        }
    } else if (name == PARAM_REG_ADDR_SIZE) {
        auto parsed = value.parse<uint8_t>();
        if (parsed.is_some() && (parsed.get_unsafe() == 1 || parsed.get_unsafe() == 2)) {
            m_config.reg_addr_size = parsed.get_unsafe();
        }
    } else if (name == PARAM_TRANSFER_SIZE) {
        auto parsed = value.parse<uint16_t>();
        if (parsed.is_some() && parsed.get_unsafe() > 0) {
            m_config.transfer_size = parsed.get_unsafe();
        }
    } else if (name == PARAM_NUM_CHANNELS) {
        auto parsed = value.parse<uint8_t>();
        if (parsed.is_some() && parsed.get_unsafe() > 0) {
            m_config.num_channels = parsed.get_unsafe();
        }
    } else if (name == PARAM_OPERATION) {
        m_config.op_mode = map_op_mode(value);
    } else if (name == PARAM_ROLE) {
        m_config.role = map_role(value);
    }
}

bool I2CNode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    if (m_is_configured) {
        DXRT_LOG_ERR("I2CNode already configured");
        return false;
    }

    for (const auto& param : params) {
        set_param(param.name, param.value, param.channel);
    }

    if (m_i2c_dev == nullptr) {
        DXRT_LOG_ERR("I2C device not set (no DT config matched)");
        return false;
    }

    if (!device_is_ready(m_i2c_dev)) {
        DXRT_LOG_ERR("I2C device not ready");
        return false;
    }

    uint32_t i2c_cfg = I2C_SPEED_SET(m_config.bus_speed) | I2C_MODE_CONTROLLER;
    int ret = i2c_configure(m_i2c_dev, i2c_cfg);
    if (ret != 0) {
        DXRT_LOG_ERR("Failed to configure I2C bus: %d", ret);
        return false;
    }

#ifdef CONFIG_I2C_TARGET
    if (m_config.role == I2CRole::TARGET) {
        memset(&m_target_cfg, 0, sizeof(m_target_cfg));
        m_target_cfg.address = m_config.target_addr;
        m_target_cfg.flags = m_config.addr_10bit ? I2C_TARGET_FLAGS_ADDR_10_BITS : 0;

        ret = i2c_target_register(m_i2c_dev, &m_target_cfg);
        if (ret != 0) {
            DXRT_LOG_ERR("Failed to register I2C target: %d", ret);
            return false;
        }
        m_is_target_registered = true;
        DXRT_LOG_INF("I2C target registered at addr=0x%02x", m_config.target_addr);
    }
#endif

    if (m_config.op_mode == I2COperationMode::READ) {
        m_output.reset();
        auto buf_cfg =
            BufferConfig::deinterleaved<uint8_t>(m_config.transfer_size, m_config.num_channels);
        m_output = atl::make_rc<Buffer>(buf_cfg);
    } else {
        m_input = atl::move(input);
        if (m_input == nullptr) {
            DXRT_LOG_ERR("WRITE mode requires an input buffer");
            return false;
        }
    }

    m_is_configured = true;

    DXRT_LOG_INF(
        "I2CNode configured: role=%s, addr=0x%02x, speed=%d, transfer=%d bytes, op=%s",
        m_config.role == I2CRole::CONTROLLER ? "controller" : "target",
        m_config.target_addr,
        m_config.bus_speed,
        m_config.transfer_size,
        m_config.op_mode == I2COperationMode::READ ? "read" : "write"
    );

    return true;
}

void I2CNode::start()
{
    if (!m_is_configured) {
        DXRT_LOG_ERR("I2CNode not configured, cannot start");
        return;
    }
    m_is_running = true;
    DXRT_LOG_INF("I2CNode started");
}

void I2CNode::stop()
{
    m_is_running = false;

#ifdef CONFIG_I2C_TARGET
    if (m_is_target_registered && m_i2c_dev != nullptr) {
        int ret = i2c_target_unregister(m_i2c_dev, &m_target_cfg);
        if (ret != 0) {
            DXRT_LOG_ERR("Failed to unregister I2C target: %d", ret);
        }
        m_is_target_registered = false;
    }
#endif

    DXRT_LOG_INF("I2CNode stopped");
}

void I2CNode::pause()
{
    m_is_running = false;
    DXRT_LOG_INF("I2CNode paused");
}

void I2CNode::resume()
{
    m_is_running = true;
    DXRT_LOG_INF("I2CNode resumed");
}

void I2CNode::poll()
{
    if (!m_is_running) {
        return;
    }

    if (m_config.op_mode == I2COperationMode::WRITE) {
        if (m_input == nullptr || !m_input->is_filled()) {
            return;
        }

        uint16_t len = m_config.transfer_size;
        if (len > m_input->size()) {
            len = static_cast<uint16_t>(m_input->size());
        }

        DXRT_LOG_DBG(
            "I2C write: addr=0x%02x, reg=0x%04x, len=%u",
            m_config.target_addr,
            m_config.has_reg_addr ? m_config.reg_addr : 0,
            len
        );
        LOG_HEXDUMP_DBG(m_input->data(), len, "I2C TX");

        m_last_status = do_i2c_write(m_input->data(), len);
        if (m_last_status != 0) {
            DXRT_LOG_ERR("I2C write failed: %d", m_last_status);
            m_error_count++;
            if (m_config.role == I2CRole::CONTROLLER && m_error_count >= 3) {
                try_bus_recovery();
            }
        } else {
            m_error_count = 0;
        }

        m_input->mark_empty();
        return;
    }

    if (m_output == nullptr || m_output->is_filled()) {
        return;
    }

    DXRT_LOG_DBG(
        "I2C read: addr=0x%02x, reg=0x%04x, len=%u",
        m_config.target_addr,
        m_config.has_reg_addr ? m_config.reg_addr : 0,
        m_config.transfer_size
    );

    m_last_status = do_i2c_read(m_output->data(), m_config.transfer_size);
    if (m_last_status == 0) {
        LOG_HEXDUMP_DBG(m_output->data(), m_config.transfer_size, "I2C RX");
        m_output->mark_filled();
        m_error_count = 0;
    } else {
        DXRT_LOG_ERR("I2C read failed: %d", m_last_status);
        m_error_count++;
        if (m_config.role == I2CRole::CONTROLLER && m_error_count >= 3) {
            try_bus_recovery();
        }
    }
}

int I2CNode::do_i2c_read(uint8_t* buf, uint16_t len)
{
    if (m_config.has_reg_addr && m_config.role == I2CRole::CONTROLLER) {
        uint8_t reg_buf[2];
        uint8_t reg_len = m_config.reg_addr_size;

        if (reg_len == 2) {
            reg_buf[0] = (m_config.reg_addr >> 8) & 0xFF;
            reg_buf[1] = m_config.reg_addr & 0xFF;
        } else {
            reg_buf[0] = m_config.reg_addr & 0xFF;
        }

        return i2c_write_read(m_i2c_dev, m_config.target_addr, reg_buf, reg_len, buf, len);
    }

    return i2c_read(m_i2c_dev, buf, len, m_config.target_addr);
}

int I2CNode::do_i2c_write(const uint8_t* buf, uint16_t len)
{
    if (m_config.has_reg_addr && m_config.role == I2CRole::CONTROLLER) {
        uint8_t reg_buf[2];
        uint8_t reg_len = m_config.reg_addr_size;

        if (reg_len == 2) {
            reg_buf[0] = (m_config.reg_addr >> 8) & 0xFF;
            reg_buf[1] = m_config.reg_addr & 0xFF;
        } else {
            reg_buf[0] = m_config.reg_addr & 0xFF;
        }

        struct i2c_msg msgs[2] = {
            {
                .buf = reg_buf,
                .len = reg_len,
                .flags = I2C_MSG_WRITE,
            },
            {
                .buf = const_cast<uint8_t*>(buf),
                .len = len,
                .flags = I2C_MSG_WRITE | I2C_MSG_STOP,
            },
        };

        return i2c_transfer(m_i2c_dev, msgs, 2, m_config.target_addr);
    }

    return i2c_write(m_i2c_dev, buf, len, m_config.target_addr);
}

int I2CNode::try_bus_recovery()
{
    DXRT_LOG_WRN("Attempting I2C bus recovery after %d consecutive errors", m_error_count);

    int ret = i2c_recover_bus(m_i2c_dev);
    if (ret == 0) {
        DXRT_LOG_INF("I2C bus recovery successful");
    } else {
        DXRT_LOG_ERR("I2C bus recovery failed: %d", ret);
    }

    m_error_count = 0;
    return ret;
}
