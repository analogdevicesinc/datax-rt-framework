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

LOG_MODULE_REGISTER(iio_uart_irq, LOG_LEVEL_INF);

#define UART_DEVICE_NODE DT_ALIAS(iio_uart)
static const struct device* const uart_dev = DEVICE_DT_GET(UART_DEVICE_NODE);

static void* uart_mutex_table[UART_MAX_NUMBER + 1];

#define RX_BUFFER_SIZE 1024

struct zephyr_uart_no_os_desc
{
    const struct device* dev;
    bool initialized;

    bool rx_throttled;
    struct ring_buf rx_ringbuf;
    uint8_t rx_ringbuffer[RX_BUFFER_SIZE];

    struct k_sem tx_sem;
    const uint8_t* tx_buf;
    size_t tx_total_len;
    size_t tx_sent_len;
};

static void interrupt_handler(const struct device* dev, void* user_data)
{
    struct zephyr_uart_no_os_desc* desc = user_data;

    // No uart_irq_is_pending() loop: the driver reads IIR before calling us,
    // which clears a TX-empty interrupt, so it would read "nothing pending" and
    // TX would stall. Check the RX and TX state directly instead.
    uart_irq_update(dev);

    while (!desc->rx_throttled && uart_irq_rx_ready(dev)) {
        uint8_t buffer[64];
        size_t len = MIN(ring_buf_space_get(&desc->rx_ringbuf), sizeof(buffer));

        if (len == 0) {
            // Throttle because ring buffer is full
            uart_irq_rx_disable(dev);
            desc->rx_throttled = true;
            break;
        }

        int recv_len = uart_fifo_read(dev, buffer, len);
        if (recv_len <= 0) {
            if (recv_len < 0) {
                LOG_ERR("Failed to read UART FIFO");
            } else {
                // RX "ready" with nothing to read: a DesignWare UART's character timeout with an
                // empty FIFO, e.g. after a glitch on RX (the DevKit's SW4 moving). Only a read of
                // RBR clears it, which the driver does only when there is data, and reading an
                // empty RBR bus-faults here. Back off until the next read instead of firing
                // forever: a received character clears it.
                uart_irq_rx_disable(dev);
                desc->rx_throttled = true;
            }
            break;
        }

        int rb_len = ring_buf_put(&desc->rx_ringbuf, buffer, recv_len);
        if (rb_len < recv_len) {
            LOG_ERR("Drop %u bytes", recv_len - rb_len);
        }
    }

    if (uart_irq_tx_ready(dev)) {
        if (desc->tx_buf && desc->tx_sent_len < desc->tx_total_len) {
            int sent = uart_fifo_fill(
                dev, &desc->tx_buf[desc->tx_sent_len], desc->tx_total_len - desc->tx_sent_len
            );

            if (sent > 0) {
                desc->tx_sent_len += sent;
            }

            if (desc->tx_sent_len == desc->tx_total_len) {
                // Everything was sent
                uart_irq_tx_disable(dev);
                desc->tx_buf = NULL;
                k_sem_give(&desc->tx_sem);
            }
        } else {
            // Spurious TX interrupt, or job was aborted
            uart_irq_tx_disable(dev);
        }
    }
}

static int32_t
zephyr_uart_no_os_init(struct no_os_uart_desc** desc, const struct no_os_uart_init_param* param)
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

    int ret = uart_configure(uart_dev, &uart_cfg);
    if (ret) {
        free(zephyr_desc);
        free(descriptor);
        return -EIO;
    }

    k_sem_init(&zephyr_desc->tx_sem, 0, 1);
    zephyr_desc->tx_buf = NULL;
    zephyr_desc->tx_total_len = 0;
    zephyr_desc->tx_sent_len = 0;

    ring_buf_init(
        &zephyr_desc->rx_ringbuf, sizeof(zephyr_desc->rx_ringbuffer), zephyr_desc->rx_ringbuffer
    );

    uart_irq_callback_user_data_set(uart_dev, interrupt_handler, zephyr_desc);
    uart_irq_rx_enable(uart_dev);

    zephyr_desc->dev = uart_dev;
    zephyr_desc->initialized = true;
    zephyr_desc->rx_throttled = false;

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

        uart_irq_rx_disable(zephyr_desc->dev);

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

    unsigned int irq_lock_key = irq_lock();
    uint32_t bytes_read = ring_buf_get(&zephyr_desc->rx_ringbuf, data, bytes_number);
    irq_unlock(irq_lock_key);

    // The ring has room again, or the ISR backed off a stuck interrupt: resume RX either way
    if (zephyr_desc->rx_throttled) {
        zephyr_desc->rx_throttled = false;
        uart_irq_rx_enable(zephyr_desc->dev);
    }

    return bytes_read;
}

static int32_t
zephyr_uart_no_os_write(struct no_os_uart_desc* desc, const uint8_t* data, uint32_t bytes_number)
{
    if (!desc || !desc->extra || !data) {
        return -EINVAL;
    }

    struct zephyr_uart_no_os_desc* zephyr_desc = desc->extra;

    if (zephyr_desc->tx_buf != NULL) {
        LOG_WRN("UART TX conflict! Another write is in progress.");
        return -EBUSY;
    }

    k_sem_reset(&zephyr_desc->tx_sem);
    zephyr_desc->tx_buf = data;
    zephyr_desc->tx_total_len = bytes_number;
    zephyr_desc->tx_sent_len = 0;

    // This will trigger the ISR immediately if the HW is ready,
    // which will then call uart_fifo_fill and start the transfer.
    uart_irq_tx_enable(zephyr_desc->dev);

    k_sem_take(&zephyr_desc->tx_sem, K_FOREVER);

    return zephyr_desc->tx_sent_len;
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
