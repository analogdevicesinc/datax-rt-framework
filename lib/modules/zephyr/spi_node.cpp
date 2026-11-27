/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "modules/zephyr/spi_node.hpp"

#include <zephyr/kernel.h>

#include "core/logging.hpp"

DXRT_LOG_MODULE_REGISTER(dxrt_spi_node, DXRT_LOG_LEVEL);

#define SPI_NODE DT_NODELABEL(spi0)

#undef DT_DRV_COMPAT
#define DT_DRV_COMPAT adi_dxrt_spi_config

struct dxrt_spi_dt_config
{
    uint32_t node_id;
    uint32_t max_frequency;
    bool cpol;
    bool cpha;
    uint8_t slave;
    uint32_t buffer_size;
    bool is_slave;
};

#define DXRT_SPI_DT_ENTRY(inst) \
    {.node_id = DT_INST_PROP(inst, node_id), \
     .max_frequency = DT_INST_PROP_OR(inst, spi_max_frequency, kDefaultSpiFrequency), \
     .cpol = DT_INST_PROP(inst, spi_cpol), \
     .cpha = DT_INST_PROP(inst, spi_cpha), \
     .slave = DT_INST_PROP_OR(inst, spi_slave, 1), \
     .buffer_size = DT_INST_PROP_OR(inst, buffer_size, kDefaultSpiBufferSize), \
     .is_slave = DT_INST_ENUM_IDX_OR(inst, spi_role, 0) == 1},

static const struct dxrt_spi_dt_config dxrt_spi_configs[] = {
    DT_INST_FOREACH_STATUS_OKAY(DXRT_SPI_DT_ENTRY)
};

using namespace ADI::dxrt;

SPINode::SPINode(NodeId id, atl::String name) : Node(id, atl::move(name))
{
    memset(&m_config, 0, sizeof(m_config));

    m_spi_dev = DEVICE_DT_GET_OR_NULL(SPI_NODE);
    if (!m_spi_dev) {
        DXRT_LOG_ERR("Failed to get SPI device");
    }

    const struct dxrt_spi_dt_config* dt_cfg = nullptr;
    for (const auto& dxrt_spi_config : dxrt_spi_configs) {
        if (dxrt_spi_config.node_id == id) {
            dt_cfg = &dxrt_spi_config;
            break;
        }
    }

    if (dt_cfg != nullptr) {
        m_config.buffer_size = dt_cfg->buffer_size;
        m_config.op_mode = SPIOperationMode::TRANSCEIVE;
        m_config.spi_cfg.frequency = dt_cfg->max_frequency;
        m_config.spi_cfg.operation = SPI_WORD_SET(8) | (dt_cfg->cpol ? SPI_MODE_CPOL : 0)
            | (dt_cfg->cpha ? SPI_MODE_CPHA : 0);
        m_config.spi_cfg.peripheral = dt_cfg->slave;
        m_config.is_slave = dt_cfg->is_slave;

        uint8_t spi_mode = (dt_cfg->cpol ? 2 : 0) | (dt_cfg->cpha ? 1 : 0);
        DXRT_LOG_INF(
            "SPI Node configured from DT: freq=%u, mode=%u, slave=%u, buf=%u, role=%s",
            dt_cfg->max_frequency,
            spi_mode,
            dt_cfg->slave,
            dt_cfg->buffer_size,
            dt_cfg->is_slave ? "slave" : "master"
        );
    } else {
        DXRT_LOG_WRN("No DT config with node-id=%u, using defaults", id);
        m_config.buffer_size = kDefaultSpiBufferSize;
        m_config.op_mode = SPIOperationMode::TRANSCEIVE;
        m_config.loopback_enabled = false;
        m_config.spi_cfg.frequency = kDefaultSpiFrequency;
        m_config.spi_cfg.operation = SPI_WORD_SET(8);
        m_config.spi_cfg.peripheral = 1;
        m_config.spi_cfg.cs = {};
    }

    m_tx_buffer = atl::UniquePtr<uint8_t[]>(new uint8_t[m_config.buffer_size]());
    m_rx_buffer = atl::UniquePtr<uint8_t[]>(new uint8_t[m_config.buffer_size]());
}

SPINode::~SPINode()
{
    stop();
}

bool SPINode::configure(RcBuffer input, atl::Span<const ParameterValue> params)
{
    if (m_is_configured) {
        DXRT_LOG_ERR("SPI node already configured");
        return false;
    }

    if (!m_spi_dev || !device_is_ready(m_spi_dev)) {
        DXRT_LOG_ERR("SPI device not ready");
        return false;
    }

    for (const auto& param : params) {
        set_param(param.name, param.value, {});
    }

    if (m_config.loopback_enabled) {
        m_config.spi_cfg.operation |= SPI_MODE_LOOP;
    }

    if (m_config.is_slave) {
        m_config.spi_cfg.operation |= SPI_OP_MODE_PERIPHERAL;
    }

    m_input = atl::move(input);

    if (m_config.op_mode != SPIOperationMode::READ && !m_input) {
        DXRT_LOG_ERR("WRITE/TRANSCEIVE mode requires an input buffer");
        return false;
    }

    if (m_config.op_mode == SPIOperationMode::READ) {
        auto buf_cfg = BufferConfig::interleaved<uint8_t>(m_config.buffer_size, 1);
        m_output = atl::make_rc<Buffer>(buf_cfg);
    } else if (m_config.op_mode == SPIOperationMode::TRANSCEIVE && m_input) {
        m_output = atl::make_rc<Buffer>(m_input->get_cfg());
    }

    m_is_configured = true;
    return true;
}

int SPINode::perform_transaction()
{
    if (!m_spi_dev) {
        DXRT_LOG_ERR("SPI device not initialized");
        return -ENODEV;
    }

    struct spi_buf tx_buf = {.buf = m_tx_buffer.get(), .len = m_tx_len};
    struct spi_buf rx_buf = {.buf = m_rx_buffer.get(), .len = m_rx_len};
    struct spi_buf_set tx_set = {.buffers = &tx_buf, .count = 1};
    struct spi_buf_set rx_set = {.buffers = &rx_buf, .count = 1};

    int ret = 0;

    DXRT_LOG_DBG(
        "SPI xact: op=%s tx_len=%u rx_len=%u freq=%u slave=%u op_flags=0x%04x",
        m_config.op_mode == SPIOperationMode::WRITE      ? "WRITE"
            : m_config.op_mode == SPIOperationMode::READ ? "READ"
                                                         : "TRANSCEIVE",
        m_tx_len,
        m_rx_len,
        m_config.spi_cfg.frequency,
        m_config.spi_cfg.peripheral,
        m_config.spi_cfg.operation
    );

    switch (m_config.op_mode) {
        case SPIOperationMode::WRITE: ret = spi_write(m_spi_dev, &m_config.spi_cfg, &tx_set); break;
        case SPIOperationMode::READ: ret = spi_read(m_spi_dev, &m_config.spi_cfg, &rx_set); break;
        case SPIOperationMode::TRANSCEIVE:
            ret = spi_transceive(m_spi_dev, &m_config.spi_cfg, &tx_set, &rx_set);
            break;
    }

    if (ret != 0) {
        DXRT_LOG_ERR("SPI transaction failed: %d", ret);
    } else {
        if (m_tx_len > 0) {
            LOG_HEXDUMP_DBG(m_tx_buffer.get(), m_tx_len, "SPI TX");
        }
        if (m_config.op_mode != SPIOperationMode::WRITE && m_rx_len > 0) {
            LOG_HEXDUMP_DBG(m_rx_buffer.get(), m_rx_len, "SPI RX");
        }
    }

    return ret;
}

void SPINode::start()
{
    DXRT_LOG_INF("Starting SPI node");
}

void SPINode::stop()
{
    m_is_configured = false;
    m_tx_len = 0;
    m_rx_len = 0;
    DXRT_LOG_INF("Stopping SPI node");
}

void SPINode::poll()
{
    if (m_config.op_mode == SPIOperationMode::READ) {
        if (m_output == nullptr || m_output->is_filled()) {
            return;
        }

        m_rx_len = m_config.buffer_size;
        int ret = perform_transaction();
        if (ret != 0) {
            return;
        }

        uint32_t out_len = m_output->size();
        if (out_len > m_rx_len) {
            out_len = m_rx_len;
        }
        memcpy(m_output->data(), m_rx_buffer.get(), out_len);
        m_output->mark_filled();
        return;
    }

    if (m_input == nullptr || m_output == nullptr) {
        return;
    }

    if (!m_input->is_filled()) {
        return;
    }

    uint32_t len = m_input->size();
    if (len > m_config.buffer_size) {
        len = m_config.buffer_size;
    }

    memcpy(m_tx_buffer.get(), m_input->data(), len);
    m_tx_len = len;
    m_rx_len = len;

    int ret = perform_transaction();
    if (ret != 0) {
        return;
    }

    if (m_config.op_mode != SPIOperationMode::WRITE) {
        uint32_t out_len = m_output->size();
        if (out_len > m_rx_len) {
            out_len = m_rx_len;
        }
        memcpy(m_output->data(), m_rx_buffer.get(), out_len);
        m_output->mark_filled();
    }

    m_input->mark_empty();
}

void SPINode::set_param(
    atl::StringView name,
    atl::StringView value,
    atl::Option<ChannelIndex> ch_index
)
{
    bool requires_reconfig =
        (name == PARAM_FREQUENCY || name == PARAM_MODE || name == PARAM_ROLE
         || name == PARAM_LOOPBACK);

    if (requires_reconfig && m_is_configured) {
        DXRT_LOG_WRN(
            "Cannot change '%.*s' while node is configured",
            static_cast<int>(name.size()),
            name.data()
        );
        return;
    }

    if (name == PARAM_FREQUENCY) {
        uint32_t freq = value.parse<uint32_t>().get_or(0);
        if (freq > 0) {
            m_config.spi_cfg.frequency = freq;
            DXRT_LOG_INF("SPI frequency set to %u Hz", freq);
        } else {
            DXRT_LOG_ERR("Invalid frequency value");
        }
        return;
    }

    if (name == PARAM_MODE) {
        uint8_t mode = value.parse<uint8_t>().get_or(0);
        if (mode <= 3) {
            m_config.spi_cfg.operation = (m_config.spi_cfg.operation & ~SPI_MODE_MASK)
                | ((mode & 0x2) ? SPI_MODE_CPOL : 0) | ((mode & 0x1) ? SPI_MODE_CPHA : 0);
            DXRT_LOG_INF("SPI mode set to %u", mode);
        } else {
            DXRT_LOG_ERR("Invalid SPI mode: %u (valid: 0-3)", mode);
        }
        return;
    }

    if (name == PARAM_OPERATION) {
        if (value == "write") {
            m_config.op_mode = SPIOperationMode::WRITE;
        } else if (value == "read") {
            m_config.op_mode = SPIOperationMode::READ;
        } else if (value == "transceive") {
            m_config.op_mode = SPIOperationMode::TRANSCEIVE;
        } else {
            DXRT_LOG_ERR(
                "Invalid operation mode: %.*s", static_cast<int>(value.size()), value.data()
            );
        }
        return;
    }

    if (name == PARAM_LOOPBACK) {
        if (value == "true" || value == "1") {
            m_config.loopback_enabled = true;
        } else if (value == "false" || value == "0") {
            m_config.loopback_enabled = false;
        } else {
            DXRT_LOG_ERR(
                "Invalid loopback value: %.*s (expected true/false)",
                static_cast<int>(value.size()),
                value.data()
            );
        }
        return;
    }

    if (name == PARAM_ROLE) {
        if (value == "slave") {
            m_config.is_slave = true;
        } else if (value == "master") {
            m_config.is_slave = false;
        } else {
            DXRT_LOG_ERR(
                "Invalid role: %.*s (expected master/slave)",
                static_cast<int>(value.size()),
                value.data()
            );
        }
        return;
    }

    DXRT_LOG_WRN("Unknown parameter: %.*s", static_cast<int>(name.size()), name.data());
}

atl::Span<const DynamicParameter> SPINode::get_params() const
{
    static constexpr DynamicParameter params[] = {
        {.name = PARAM_FREQUENCY},
        {.name = PARAM_MODE},
        {.name = PARAM_OPERATION},
        {.name = PARAM_LOOPBACK},
        {.name = PARAM_ROLE},
    };

    return params;
}

atl::String SPINode::get_param(atl::StringView name, ChannelIndex ch_index) const
{
    if (name == PARAM_FREQUENCY) {
        return atl::String::from(static_cast<int>(m_config.spi_cfg.frequency));
    }
    if (name == PARAM_MODE) {
        uint8_t mode = ((m_config.spi_cfg.operation & SPI_MODE_CPOL) ? 2 : 0)
            | ((m_config.spi_cfg.operation & SPI_MODE_CPHA) ? 1 : 0);
        return atl::String::from(static_cast<int>(mode));
    }
    if (name == PARAM_OPERATION) {
        switch (m_config.op_mode) {
            case SPIOperationMode::WRITE: return "write";
            case SPIOperationMode::READ: return "read";
            case SPIOperationMode::TRANSCEIVE: return "transceive";
            default: return {};
        }
    }
    if (name == PARAM_LOOPBACK) {
        return atl::String::from(m_config.loopback_enabled);
    }
    if (name == PARAM_ROLE) {
        return m_config.is_slave ? "slave" : "master";
    }
    return {};
}
