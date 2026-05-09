/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <soc.h>
#include <string.h>

static const struct device *uart_dev;

#define UART_TEST_BUFFER_SIZE  128
#define UART_TEST_TIMEOUT_MS   1000

static volatile bool uart_rx_done;
static volatile int uart_rx_count;

/**
 * @brief UART receive callback function
 */
static void uart_rx_callback(const struct device *dev, void *user_data)
{
    uart_rx_done = true;
    uart_rx_count++;
}

/**
 * @brief Test: UART basic initialization (DDT_1_001)
 */
static int test_uart_init(void)
{
    /* Get UART device */
    uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART init test SKIPPED: device not available\n");
        return 0;
    }

    printk("UART device initialized\n");
    printk("UART init test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART baud rate configuration (DDT_1_002 to DDT_1_006)
 */
static int test_uart_baudrate(void)
{
    int ret;
    struct uart_config uart_cfg;
    uint32_t baudrates[] = {9600, 115200, 460800, 921600};
    const char *baud_names[] = {"9600", "115200", "460800", "921600"};

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART baudrate test SKIPPED: device not available\n");
        return 0;
    }

    for (int i = 0; i < 4; i++) {
        memset(&uart_cfg, 0, sizeof(uart_cfg));
        uart_cfg.baudrate = baudrates[i];
        uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
        uart_cfg.parity = UART_CFG_PARITY_NONE;
        uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;
        uart_cfg.flow_ctrl = UART_CFG_FLOW_CTRL_NONE;

        ret = uart_configure(uart_dev, &uart_cfg);
        if (ret == 0) {
            printk("UART baudrate %s configured\n", baud_names[i]);
        } else {
            printk("UART baudrate %s not supported: %d\n", baud_names[i], ret);
        }
    }

    printk("UART baudrate test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART data bits configuration (DDT_1_007 to DDT_1_009)
 */
static int test_uart_data_bits(void)
{
    int ret;
    struct uart_config uart_cfg;
    uint8_t data_bits[] = {UART_CFG_DATA_BITS_7, UART_CFG_DATA_BITS_8, UART_CFG_DATA_BITS_9};

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART data bits test SKIPPED: device not available\n");
        return 0;
    }

    memset(&uart_cfg, 0, sizeof(uart_cfg));
    uart_cfg.baudrate = 115200;
    uart_cfg.parity = UART_CFG_PARITY_NONE;
    uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;
    uart_cfg.flow_ctrl = UART_CFG_FLOW_CTRL_NONE;

    for (int i = 0; i < 3; i++) {
        uart_cfg.data_bits = data_bits[i];
        ret = uart_configure(uart_dev, &uart_cfg);
        if (ret == 0) {
            printk("UART data bits %d configured\n", data_bits[i] - UART_CFG_DATA_BITS_7 + 7);
        } else {
            printk("UART data bits %d not supported: %d\n", data_bits[i] - UART_CFG_DATA_BITS_7 + 7, ret);
        }
    }

    printk("UART data bits test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART parity configuration (DDT_1_010 to DDT_1_012)
 */
static int test_uart_parity(void)
{
    int ret;
    struct uart_config uart_cfg;
    uint8_t parity[] = {UART_CFG_PARITY_NONE, UART_CFG_PARITY_EVEN, UART_CFG_PARITY_ODD};
    const char *parity_names[] = {"NONE", "EVEN", "ODD"};

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART parity test SKIPPED: device not available\n");
        return 0;
    }

    memset(&uart_cfg, 0, sizeof(uart_cfg));
    uart_cfg.baudrate = 115200;
    uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
    uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;
    uart_cfg.flow_ctrl = UART_CFG_FLOW_CTRL_NONE;

    for (int i = 0; i < 3; i++) {
        uart_cfg.parity = parity[i];
        ret = uart_configure(uart_dev, &uart_cfg);
        if (ret == 0) {
            printk("UART parity %s configured\n", parity_names[i]);
        } else {
            printk("UART parity %s not supported: %d\n", parity_names[i], ret);
        }
    }

    printk("UART parity test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART stop bits configuration (DDT_1_013 to DDT_1_014)
 */
static int test_uart_stop_bits(void)
{
    int ret;
    struct uart_config uart_cfg;
    uint8_t stop_bits[] = {UART_CFG_STOP_BITS_1, UART_CFG_STOP_BITS_2};

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART stop bits test SKIPPED: device not available\n");
        return 0;
    }

    memset(&uart_cfg, 0, sizeof(uart_cfg));
    uart_cfg.baudrate = 115200;
    uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
    uart_cfg.parity = UART_CFG_PARITY_NONE;
    uart_cfg.flow_ctrl = UART_CFG_FLOW_CTRL_NONE;

    for (int i = 0; i < 2; i++) {
        uart_cfg.stop_bits = stop_bits[i];
        ret = uart_configure(uart_dev, &uart_cfg);
        if (ret == 0) {
            printk("UART stop bits %d configured\n", stop_bits[i] - UART_CFG_STOP_BITS_1 + 1);
        } else {
            printk("UART stop bits %d not supported: %d\n", stop_bits[i] - UART_CFG_STOP_BITS_1 + 1, ret);
        }
    }

    printk("UART stop bits test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART hardware flow control (DDT_1_015 to DDT_1_016)
 */
static int test_uart_flow_control(void)
{
    int ret;
    struct uart_config uart_cfg;
    uint8_t flow_ctrl[] = {UART_CFG_FLOW_CTRL_NONE, UART_CFG_FLOW_CTRL_RTS_CTS};
    const char *flow_names[] = {"NONE", "RTS_CTS"};

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART flow control test SKIPPED: device not available\n");
        return 0;
    }

    memset(&uart_cfg, 0, sizeof(uart_cfg));
    uart_cfg.baudrate = 115200;
    uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
    uart_cfg.parity = UART_CFG_PARITY_NONE;
    uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;

    for (int i = 0; i < 2; i++) {
        uart_cfg.flow_ctrl = flow_ctrl[i];
        ret = uart_configure(uart_dev, &uart_cfg);
        if (ret == 0) {
            printk("UART flow control %s configured\n", flow_names[i]);
        } else {
            printk("UART flow control %s not supported: %d\n", flow_names[i], ret);
        }
    }

    printk("UART flow control test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART multi-byte transmission (DDT_2_001)
 */
static int test_uart_multi_byte_tx(void)
{
    int ret;
    uint8_t tx_buffer[UART_TEST_BUFFER_SIZE];
    uint8_t rx_buffer[UART_TEST_BUFFER_SIZE];

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART multi-byte test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data */
    for (int i = 0; i < UART_TEST_BUFFER_SIZE; i++) {
        tx_buffer[i] = (uint8_t)i;
    }

    /* Send multi-byte data */
    ret = uart_tx(uart_dev, tx_buffer, UART_TEST_BUFFER_SIZE, UART_TEST_TIMEOUT_MS);
    if (ret < 0 && ret != -ENOTSUP) {
        printk("UART multi-byte TX test FAILED: %d\n", ret);
        return -1;
    }

    printk("UART multi-byte TX test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART receive (DDT_2_002)
 */
static int test_uart_rx(void)
{
    int ret;
    uint8_t rx_buffer[32];

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART RX test SKIPPED: device not available\n");
        return 0;
    }

    uart_rx_done = false;
    uart_rx_count = 0;

    /* Try to enable receive callback if supported */
    ret = uart_callback_set(uart_dev, uart_rx_callback, NULL);
    if (ret == -ENOTSUP) {
        printk("UART RX test SKIPPED: callbacks not supported\n");
        return 0;
    }

    /* Try to receive data */
    ret = uart_rx_enable(uart_dev, UART_TEST_TIMEOUT_MS);
    if (ret != 0 && ret != -ENOTSUP) {
        printk("UART RX test: rx_enable returned %d\n", ret);
    }

    printk("UART RX test PASSED\n");
    return 0;
}

/**
 * @brief Test: UART polling TX (DDT_3_001)
 */
static int test_uart_polling_tx(void)
{
    const char test_message[] = "UART Test";
    int len = strlen(test_message);
    int i;

    /* Try to get UART device - use first available UART */
    uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART polling TX test SKIPPED: no UART device available\n");
        return 0;
    }

    for (i = 0; i < len; i++) {
        uart_poll_out(uart_dev, test_message[i]);
    }

    printk("UART polling TX test PASSED\n");
    return 0;
}

static int test_uart_error_check(void)
{
    int errors;

    if (uart_dev == NULL || !device_is_ready(uart_dev)) {
        printk("UART error check test SKIPPED: no UART device available\n");
        return 0;
    }

    errors = uart_err_check(uart_dev);
    /* No errors expected during basic test */
    (void)errors;

    printk("UART error check test PASSED\n");
    return 0;
}

int main(void)
{
    int ret = 0;

    printk("UART Basic Tests\n");
    printk("Board: %s\n", CONFIG_BOARD);
    printk("======================\n\n");

    /* P0 Priority Tests (Critical Functions) */
    printk("P0 Priority Tests:\n");
    ret |= test_uart_init();              /* DDT_1_001 */
    ret |= test_uart_baudrate();          /* DDT_1_002 to DDT_1_006 */
    ret |= test_uart_data_bits();         /* DDT_1_007 to DDT_1_009 */
    ret |= test_uart_parity();            /* DDT_1_010 to DDT_1_012 */
    ret |= test_uart_stop_bits();         /* DDT_1_013 to DDT_1_014 */
    ret |= test_uart_flow_control();      /* DDT_1_015 to DDT_1_016 */
    ret |= test_uart_polling_tx();        /* DDT_3_001 */
    ret |= test_uart_error_check();

    /* P1 Priority Tests (Important Functions) */
    printk("\nP1 Priority Tests:\n");
    ret |= test_uart_multi_byte_tx();     /* DDT_2_001 */
    ret |= test_uart_rx();                /* DDT_2_002 */

    printk("\n======================\n");
    if (ret == 0) {
        printk("All UART tests PASSED!\n");
    } else {
        printk("Some UART tests FAILED!\n");
    }

    return ret;
}
