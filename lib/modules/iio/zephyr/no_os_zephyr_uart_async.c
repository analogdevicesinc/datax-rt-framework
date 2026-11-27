/*
 * Copyright (c) 2026 Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/irq.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/ring_buffer.h>

#include "no_os_mutex.h"
#include "no_os_zephyr_uart.h"

LOG_MODULE_REGISTER(iio_uart, LOG_LEVEL_INF);

#define UART_DEVICE_NODE DT_ALIAS(iio_uart)
static const struct device* const uart_dev = DEVICE_DT_GET(UART_DEVICE_NODE);

static void* uart_mutex_table[UART_MAX_NUMBER + 1];

#define RX_RING_BUFFER_SIZE 1024
#define RX_ASYNC_BUFFER_SIZE 64
// Timeout for async RX. Gathers data for X ms or until buffer is full.
#define RX_TIMEOUT_US (10 * USEC_PER_MSEC)

struct zephyr_uart_no_os_desc
{
    const struct device* dev;
    bool initialized;

    struct ring_buf rx_ringbuf;
    uint8_t rx_ringbuffer[RX_RING_BUFFER_SIZE];
    uint8_t rx_buf_1[RX_ASYNC_BUFFER_SIZE];
    uint8_t rx_buf_2[RX_ASYNC_BUFFER_SIZE];
    uint8_t* rx_next_buf;
};

static void uart_async_cb(const struct device* dev, struct uart_event* evt, void* user_data)
{
    struct zephyr_uart_no_os_desc* desc = user_data;
    int ret;

    switch (evt->type) {
        case UART_TX_DONE:
            // This should never be received
            break;

        case UART_TX_ABORTED: LOG_WRN("UART TX aborted"); break;

        case UART_RX_RDY: {
            /* Data received. Copy it from the async buffer to our internal ring buffer. */
            uint8_t* data_ptr = evt->data.rx.buf + evt->data.rx.offset;
            size_t len = evt->data.rx.len;

            if (len > 0) {
                LOG_HEXDUMP_INF(data_ptr, len, "UART RX data:");
                int rb_len = ring_buf_put(&desc->rx_ringbuf, data_ptr, len);
                if (rb_len < len) {
                    LOG_ERR("Ring buffer full, dropped %u bytes", len - rb_len);
                }
            } else {
                LOG_WRN("UART_RX_RDY event with 0 length (timeout).");
            }
            break;
        }

        case UART_RX_BUF_RELEASED: {
            if (desc->rx_next_buf) {
                LOG_ERR("A buffer is already available, this should not happen");
            }
            desc->rx_next_buf = evt->data.rx_buf.buf;
            break;
        }

        case UART_RX_BUF_REQUEST: {
            if (desc->rx_next_buf) {
                ret = uart_rx_buf_rsp(dev, desc->rx_next_buf, RX_ASYNC_BUFFER_SIZE);
                if (ret) {
                    LOG_ERR("Failed to supply next RX buffer: %d", ret);
                } else {
                    LOG_DBG("Supplied next RX buffer");
                    desc->rx_next_buf = NULL;
                }
            } else {
                LOG_ERR(
                    "UART_RX_BUF_REQUEST received, but both buffers already in use. Driver may "
                    "stall."
                );
            }
            break;
        }

        case UART_RX_DISABLED: LOG_DBG("UART RX disabled"); break;

        case UART_RX_STOPPED:
            LOG_ERR("UART RX stopped due to error: %d", evt->data.rx_stop.reason);
            break;

        default: break;
    }
}

static int32_t
zephyr_uart_no_os_init(struct no_os_uart_desc** desc, struct no_os_uart_init_param* param)
{
    struct no_os_uart_desc* descriptor;
    struct zephyr_uart_no_os_desc* zephyr_desc;

    if (!desc || !param) {
        return -EINVAL;
    }

    descriptor = (struct no_os_uart_desc*) calloc(1, sizeof(*descriptor));
    if (!descriptor) {
        return -ENOMEM;
    }

    zephyr_desc = (struct zephyr_uart_no_os_desc*) calloc(1, sizeof(*zephyr_desc));
    if (!zephyr_desc) {
        free(descriptor);
        return -ENOMEM;
    }

    struct uart_config uart_cfg = {
        .baudrate = param->baud_rate,
        .parity = (param->parity == NO_OS_UART_PAR_NO) ? UART_CFG_PARITY_NONE
            : (param->parity == NO_OS_UART_PAR_EVEN)   ? UART_CFG_PARITY_EVEN
                                                       : UART_CFG_PARITY_ODD,
        .stop_bits =
            (param->stop == NO_OS_UART_STOP_1_BIT) ? UART_CFG_STOP_BITS_1 : UART_CFG_STOP_BITS_2,
        .data_bits = (param->size == NO_OS_UART_CS_8) ? UART_CFG_DATA_BITS_8 : UART_CFG_DATA_BITS_7,
        .flow_ctrl = UART_CFG_FLOW_CTRL_NONE
    };

    uart_rx_disable(uart_dev);
    uart_tx_abort(uart_dev);

    int ret = uart_configure(uart_dev, &uart_cfg);
    if (ret) {
        free(zephyr_desc);
        free(descriptor);
        return -EIO;
    }

    zephyr_desc->rx_next_buf = zephyr_desc->rx_buf_2;

    ring_buf_init(
        &zephyr_desc->rx_ringbuf, sizeof(zephyr_desc->rx_ringbuffer), zephyr_desc->rx_ringbuffer
    );

    ret = uart_callback_set(uart_dev, uart_async_cb, zephyr_desc);
    if (ret) {
        LOG_ERR("Failed to set UART callback: %d", ret);
        free(zephyr_desc);
        free(descriptor);
        return -EIO;
    }

    /* Start async RX with the first buffer */
    ret = uart_rx_enable(uart_dev, zephyr_desc->rx_buf_1, RX_ASYNC_BUFFER_SIZE, RX_TIMEOUT_US);
    if (ret) {
        LOG_ERR("Failed to enable UART RX: %d", ret);
        free(zephyr_desc);
        free(descriptor);
        return -EIO;
    }

    zephyr_desc->dev = uart_dev;
    zephyr_desc->initialized = true;

    descriptor->device_id = param->device_id;
    descriptor->irq_id = param->irq_id;
    descriptor->baud_rate = param->baud_rate;
    descriptor->platform_ops = param->platform_ops;
    descriptor->extra = zephyr_desc;

    no_os_mutex_init(&(uart_mutex_table[param->device_id]));
    descriptor->mutex = uart_mutex_table[param->device_id];

    *desc = descriptor;
    return 0;
}

static int32_t zephyr_uart_no_os_remove(struct no_os_uart_desc* desc)
{
    if (!desc) {
        return -EINVAL;
    }

    if (desc->extra) {
        struct zephyr_uart_no_os_desc* zephyr_desc = desc->extra;

        uart_rx_disable(zephyr_desc->dev);

        free(desc->extra);
    }

    no_os_mutex_remove(desc->mutex);
    uart_mutex_table[desc->device_id] = NULL;

    free(desc);
    return 0;
}

static int32_t
zephyr_uart_no_os_read(struct no_os_uart_desc* desc, uint8_t* data, uint32_t bytes_number)
{
    if (!desc || !desc->extra || !data) {
        return -EINVAL;
    }

    struct zephyr_uart_no_os_desc* zephyr_desc = desc->extra;

    uint32_t bytes_read = ring_buf_get(&zephyr_desc->rx_ringbuf, data, bytes_number);

    return bytes_read;
}

static int32_t
zephyr_uart_no_os_write(struct no_os_uart_desc* desc, const uint8_t* data, uint32_t bytes_number)
{
    if (!desc || !desc->extra || !data) {
        return -EINVAL;
    }

    struct zephyr_uart_no_os_desc* zephyr_desc = desc->extra;

    int ret = uart_tx(zephyr_desc->dev, data, bytes_number, SYS_FOREVER_US);
    if (ret) {
        LOG_ERR("uart_tx failed: %d", ret);
        return ret;
    }

    return bytes_number;
}

static uint32_t zephyr_uart_no_os_get_errors(struct no_os_uart_desc* desc)
{
    return 0;
}


const struct no_os_uart_platform_ops zephyr_uart_no_os_ops = {
    .init = zephyr_uart_no_os_init,
    .read = zephyr_uart_no_os_read,
    .write = zephyr_uart_no_os_write,
    .read_nonblocking = zephyr_uart_no_os_read,
    .write_nonblocking = zephyr_uart_no_os_write,
    .remove = zephyr_uart_no_os_remove,
    .get_errors = zephyr_uart_no_os_get_errors
};
