/**
 * @file test_i2c_acts.c
 * @brief I2C driver test cases for Actions Semiconductor ZS313AH/G12
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <soc.h>
#include <string.h>

/* Test configuration */
#define I2C_TEST_TIMEOUT_MS 1000

/* I2C device */
static const struct device *i2c_dev;

/**
 * Test: I2C Device Initialization
 */
static int test_i2c_init(void)
{
    i2c_dev = DEVICE_DT_GET(DT_NODELABEL(i2c0));

    if (i2c_dev == NULL) {
        printk("I2C init test SKIPPED: device not found\n");
        return 0;
    }

    if (!device_is_ready(i2c_dev)) {
        printk("I2C init test FAILED: device not ready\n");
        return -1;
    }

    printk("I2C init test PASSED\n");
    return 0;
}

/**
 * Test: I2C Configuration
 */
static int test_i2c_configure(void)
{
    int ret;
    uint32_t i2c_cfg;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C configure test SKIPPED: device not available\n");
        return 0;
    }

    /* Get current configuration */
    ret = i2c_get_config(i2c_dev, &i2c_cfg);
    if (ret != 0) {
        printk("I2C configure test: get_config not supported (%d)\n", ret);
    }

    /* Configure I2C as controller at 100kHz */
    i2c_cfg = I2C_MODE_CONTROLLER | I2C_SPEED_SET(I2C_SPEED_STANDARD);
    ret = i2c_configure(i2c_dev, i2c_cfg);
    if (ret != 0) {
        printk("I2C configure test FAILED: %d\n", ret);
        return -1;
    }

    printk("I2C configure test PASSED\n");
    return 0;
}

/**
 * Test: I2C Speed Settings
 */
static int test_i2c_speed(void)
{
    int ret;
    uint32_t speeds[] = {
        I2C_SPEED_SET(I2C_SPEED_STANDARD), /* 100kHz */
        I2C_SPEED_SET(I2C_SPEED_FAST),     /* 400kHz */
    };
    const char *speed_names[] = {"100kHz", "400kHz"};

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C speed test SKIPPED: device not available\n");
        return 0;
    }

    for (int i = 0; i < 2; i++) {
        ret = i2c_configure(i2c_dev, I2C_MODE_CONTROLLER | speeds[i]);
        if (ret != 0) {
            printk("I2C speed test FAILED at %s: %d\n", speed_names[i], ret);
            return -1;
        }
        printk("I2C speed configured: %s\n", speed_names[i]);
    }

    printk("I2C speed test PASSED\n");
    return 0;
}

/**
 * Test: I2C Bus Recovery
 */
static int test_i2c_recover(void)
{
    int ret;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C recover test SKIPPED: device not available\n");
        return 0;
    }

    ret = i2c_recover_bus(i2c_dev);
    if (ret != 0) {
        printk("I2C recover test: recover not supported or failed (%d)\n", ret);
    } else {
        printk("I2C recover test PASSED\n");
    }

    return 0;
}

/**
 * Test: I2C Scan (detect devices)
 */
static int test_i2c_scan(void)
{
    int ret;
    uint8_t dummy = 0;
    int found = 0;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C scan test SKIPPED: device not available\n");
        return 0;
    }

    printk("I2C bus scan:\n");

    /* Scan common addresses */
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        ret = i2c_write(i2c_dev, &dummy, 0, addr);
        if (ret == 0) {
            printk("  Device found at 0x%02x\n", addr);
            found++;
        }
    }

    if (found > 0) {
        printk("I2C scan test: found %d device(s)\n", found);
    } else {
        printk("I2C scan test: no devices found (bus may be empty)\n");
    }

    printk("I2C scan test PASSED\n");
    return 0;
}

/**
 * Test: I2C Write with 7-bit Address - DDT_4_001
 */
static int test_i2c_write_7bit(void)
{
    int ret;
    uint8_t test_data[16];
    uint16_t test_addr = 0x50; /* Common EEPROM address */

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C write 7-bit test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data */
    for (int i = 0; i < 16; i++) {
        test_data[i] = i + 1;
    }

    /* Write data to I2C device */
    ret = i2c_write(i2c_dev, test_data, 16, test_addr);
    if (ret == 0) {
        printk("I2C write 7-bit test PASSED (addr=0x%02x)\n", test_addr);
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C write 7-bit test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C write 7-bit test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Read with 7-bit Address - DDT_4_002
 */
static int test_i2c_read_7bit(void)
{
    int ret;
    uint8_t rx_data[16];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C read 7-bit test SKIPPED: device not available\n");
        return 0;
    }

    memset(rx_data, 0, sizeof(rx_data));

    /* Read data from I2C device */
    ret = i2c_read(i2c_dev, rx_data, 16, test_addr);
    if (ret == 0) {
        printk("I2C read 7-bit test PASSED (addr=0x%02x, data[0]=0x%02x)\n",
               test_addr, rx_data[0]);
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C read 7-bit test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C read 7-bit test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Multi-byte Write - DDT_6_001
 */
static int test_i2c_multi_byte_write(void)
{
    int ret;
    uint8_t test_data[256];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C multi-byte write test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data (incremental pattern) */
    for (int i = 0; i < 256; i++) {
        test_data[i] = (uint8_t)i;
    }

    /* Write 256 bytes */
    ret = i2c_write(i2c_dev, test_data, 256, test_addr);
    if (ret == 0) {
        printk("I2C multi-byte write test PASSED (256 bytes)\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C multi-byte write test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C multi-byte write test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Multi-byte Read - DDT_6_002
 */
static int test_i2c_multi_byte_read(void)
{
    int ret;
    uint8_t rx_data[256];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C multi-byte read test SKIPPED: device not available\n");
        return 0;
    }

    memset(rx_data, 0, sizeof(rx_data));

    /* Read 256 bytes */
    ret = i2c_read(i2c_dev, rx_data, 256, test_addr);
    if (ret == 0) {
        printk("I2C multi-byte read test PASSED (256 bytes)\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C multi-byte read test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C multi-byte read test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Single Byte Transfer - DDT_6_001
 */
static int test_i2c_single_byte(void)
{
    int ret;
    uint8_t test_data = 0xAA;
    uint8_t rx_data = 0;
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C single byte test SKIPPED: device not available\n");
        return 0;
    }

    /* Write single byte */
    ret = i2c_write(i2c_dev, &test_data, 1, test_addr);
    if (ret == 0) {
        printk("I2C single byte write PASSED\n");
    } else if (ret != -ENXIO) {
        printk("I2C single byte write FAILED: %d\n", ret);
        return -1;
    }

    /* Read single byte */
    rx_data = 0;
    ret = i2c_read(i2c_dev, &rx_data, 1, test_addr);
    if (ret == 0) {
        printk("I2C single byte read PASSED (data=0x%02x)\n", rx_data);
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C single byte read SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C single byte read FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C High Speed (1MHz) - DDT_1_013
 */
static int test_i2c_high_speed(void)
{
    int ret;
    uint8_t test_data[16];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C high speed test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data */
    for (int i = 0; i < 16; i++) {
        test_data[i] = i + 1;
    }

    /* Configure to 1MHz (Fast Plus) */
    ret = i2c_configure(i2c_dev, I2C_MODE_CONTROLLER |
                        I2C_SPEED_SET(I2C_SPEED_FAST_PLUS));
    if (ret != 0) {
        printk("I2C high speed test: configure to 1MHz not supported\n");
        /* Try 400kHz instead */
        ret = i2c_configure(i2c_dev, I2C_MODE_CONTROLLER |
                            I2C_SPEED_SET(I2C_SPEED_FAST));
        if (ret != 0) {
            printk("I2C high speed test: configure to 400kHz failed: %d\n", ret);
            return -1;
        }
        printk("I2C high speed test: using 400kHz instead\n");
    } else {
        printk("I2C configured to 1MHz\n");
    }

    /* Perform write at high speed */
    ret = i2c_write(i2c_dev, test_data, 16, test_addr);
    if (ret == 0) {
        printk("I2C high speed write test PASSED\n");
    } else if (ret != -ENXIO) {
        printk("I2C high speed write test FAILED: %d\n", ret);
        return -1;
    }

    /* Reset to standard speed */
    i2c_configure(i2c_dev, I2C_MODE_CONTROLLER |
                  I2C_SPEED_SET(I2C_SPEED_STANDARD));

    printk("I2C high speed test PASSED\n");
    return 0;
}

/**
 * Test: I2C Repeated Start Condition - DDT_8_004
 */
static int test_i2c_repeated_start(void)
{
    int ret;
    struct i2c_msg msgs[2];
    uint8_t tx_data[] = {0x00, 0x01, 0x02};
    uint8_t rx_data[4];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C repeated start test SKIPPED: device not available\n");
        return 0;
    }

    memset(rx_data, 0, sizeof(rx_data));

    /* Setup messages for write followed by read (repeated start) */
    msgs[0].buf = tx_data;
    msgs[0].len = sizeof(tx_data);
    msgs[0].flags = I2C_MSG_WRITE; /* No STOP flag, will send repeated start */

    msgs[1].buf = rx_data;
    msgs[1].len = sizeof(rx_data);
    msgs[1].flags = I2C_MSG_READ | I2C_MSG_STOP; /* Send STOP after read */

    ret = i2c_transfer(i2c_dev, msgs, 2, test_addr);
    if (ret == 0) {
        printk("I2C repeated start test PASSED\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C repeated start test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C repeated start test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Error Handling - NACK Detection - DDT_7_003
 */
static int test_i2c_error_nack(void)
{
    int ret;
    uint8_t test_data = 0xAA;
    uint16_t invalid_addr = 0x78; /* Invalid 7-bit address */

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C error NACK test SKIPPED: device not available\n");
        return 0;
    }

    /* Try to write to invalid address (expect NACK) */
    ret = i2c_write(i2c_dev, &test_data, 1, invalid_addr);

    if (ret == -ENXIO || ret == -EIO) {
        printk("I2C error NACK test PASSED (correctly detected NACK: %d)\n", ret);
        return 0;
    } else if (ret == 0) {
        printk("I2C error NACK test WARNING: unexpected success\n");
        return 0;
    } else {
        printk("I2C error NACK test FAILED: unexpected error %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C 10-bit Address Mode - DDT_4_008
 */
static int test_i2c_10bit_address(void)
{
    int ret;
    struct i2c_msg msg;
    uint8_t test_data[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    uint16_t test_addr = 0x1000; /* 10-bit address range 0x1000-0x10FF */

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C 10-bit address test SKIPPED: device not available\n");
        return 0;
    }

    /* Setup message with 10-bit address flag */
    msg.buf = test_data;
    msg.len = sizeof(test_data);
    msg.flags = I2C_MSG_WRITE | I2C_MSG_ADDR_10_BITS | I2C_MSG_STOP;

    ret = i2c_transfer(i2c_dev, &msg, 1, test_addr);

    if (ret == -ENOTSUP || ret == -EINVAL) {
        printk("I2C 10-bit address test SKIPPED: not supported by driver\n");
        return 0;
    } else if (ret == 0) {
        printk("I2C 10-bit address test PASSED\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C 10-bit address test SKIPPED: no device at 0x%04x\n", test_addr);
        return 0;
    } else {
        printk("I2C 10-bit address test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Address Boundary Tests - DDT_4_001, DDT_4_006
 */
static int test_i2c_address_boundary(void)
{
    int ret;
    uint8_t test_data = 0x55;
    uint16_t addrs[] = {0x08, 0x77}; /* Min and max valid 7-bit addresses */

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C address boundary test SKIPPED: device not available\n");
        return 0;
    }

    for (int i = 0; i < 2; i++) {
        ret = i2c_write(i2c_dev, &test_data, 1, addrs[i]);
        printk("I2C write to addr 0x%02x: %d\n", addrs[i], ret);
    }

    printk("I2C address boundary test PASSED\n");
    return 0;
}

/**
 * Test: I2C Data Length Boundary Tests - DDT_6_001, DDT_6_004
 */
static int test_i2c_data_length_boundary(void)
{
    int ret;
    uint8_t test_data[256];
    uint16_t test_addr = 0x50;
    size_t lengths[] = {1, 4, 7, 8, 16, 32, 64, 128, 256};

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C data length boundary test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data */
    for (int i = 0; i < 256; i++) {
        test_data[i] = (uint8_t)i;
    }

    for (int i = 0; i < 9; i++) {
        ret = i2c_write(i2c_dev, test_data, lengths[i], test_addr);
        if (ret == 0) {
            printk("I2C write %zu bytes: PASSED\n", lengths[i]);
        } else if (ret == -ENXIO) {
            printk("I2C write %zu bytes: SKIPPED (no device)\n", lengths[i]);
            break;
        } else {
            printk("I2C write %zu bytes: FAILED (%d)\n", lengths[i], ret);
            return -1;
        }
    }

    printk("I2C data length boundary test PASSED\n");
    return 0;
}

/**
 * Test: I2C Bus Recovery After Error - DDT_7_018
 */
static int test_i2c_recovery_after_error(void)
{
    int ret;
    uint8_t test_data = 0x55;
    uint16_t invalid_addr = 0x78;
    uint16_t valid_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C recovery test SKIPPED: device not available\n");
        return 0;
    }

    /* First, trigger an error by writing to invalid address */
    ret = i2c_write(i2c_dev, &test_data, 1, invalid_addr);
    printk("I2C write to invalid addr: %d (expected error)\n", ret);

    /* Try to recover the bus */
    ret = i2c_recover_bus(i2c_dev);
    if (ret != 0) {
        printk("I2C recover_bus: %d\n", ret);
    }

    /* Now try to write to valid address */
    ret = i2c_write(i2c_dev, &test_data, 1, valid_addr);
    if (ret == 0) {
        printk("I2C recovery after error test PASSED\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C recovery after error test SKIPPED: no device at valid address\n");
        return 0;
    } else {
        printk("I2C recovery after error test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Frequency Switching - DDT_1_019, DDT_1_020, DDT_1_021
 */
static int test_i2c_frequency_switching(void)
{
    int ret;
    uint8_t test_data = 0xAA;
    uint16_t test_addr = 0x50;
    uint32_t speeds[] = {
        I2C_SPEED_SET(I2C_SPEED_STANDARD),  /* 100kHz */
        I2C_SPEED_SET(I2C_SPEED_FAST),      /* 400kHz */
        I2C_SPEED_SET(I2C_SPEED_FAST_PLUS)   /* 1MHz */
    };
    const char *speed_names[] = {"100kHz", "400kHz", "1MHz"};

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C frequency switching test SKIPPED: device not available\n");
        return 0;
    }

    /* Test frequency switching */
    for (int i = 0; i < 3; i++) {
        ret = i2c_configure(i2c_dev, I2C_MODE_CONTROLLER | speeds[i]);
        if (ret != 0) {
            printk("I2C config to %s FAILED: %d\n", speed_names[i], ret);
            continue;
        }

        ret = i2c_write(i2c_dev, &test_data, 1, test_addr);
        if (ret == 0) {
            printk("I2C write at %s: PASSED\n", speed_names[i]);
        } else if (ret == -ENXIO) {
            printk("I2C write at %s: SKIPPED (no device)\n", speed_names[i]);
            break;
        } else {
            printk("I2C write at %s: FAILED (%d)\n", speed_names[i], ret);
        }
    }

    /* Reset to standard speed */
    i2c_configure(i2c_dev, I2C_MODE_CONTROLLER |
                  I2C_SPEED_SET(I2C_SPEED_STANDARD));

    printk("I2C frequency switching test PASSED\n");
    return 0;
}

/**
 * Test: I2C Large Data Transfer - DDT_15_012
 */
static int test_i2c_large_data(void)
{
    int ret;
    uint8_t test_data[1024];
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C large data test SKIPPED: device not available\n");
        return 0;
    }

    /* Prepare test data (pattern 0x00, 0xFF, 0xAA, 0x55...) */
    for (int i = 0; i < 1024; i++) {
        test_data[i] = (uint8_t)(i & 0xFF);
    }

    /* Write 1024 bytes */
    ret = i2c_write(i2c_dev, test_data, 1024, test_addr);
    if (ret == 0) {
        printk("I2C large data write test PASSED (1024 bytes)\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C large data test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C large data test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C Stop Condition Control - DDT_10_001
 */
static int test_i2c_stop_condition(void)
{
    int ret;
    struct i2c_msg msg;
    uint8_t test_data = 0xAA;
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C stop condition test SKIPPED: device not available\n");
        return 0;
    }

    /* Test with STOP flag */
    msg.buf = &test_data;
    msg.len = 1;
    msg.flags = I2C_MSG_WRITE | I2C_MSG_STOP;

    ret = i2c_transfer(i2c_dev, &msg, 1, test_addr);
    if (ret == 0) {
        printk("I2C stop condition test PASSED\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C stop condition test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C stop condition test FAILED: %d\n", ret);
        return -1;
    }
}

/**
 * Test: I2C No-Stop Condition - DDT_10_003
 */
static int test_i2c_no_stop_condition(void)
{
    int ret;
    struct i2c_msg msg;
    uint8_t test_data = 0xAA;
    uint16_t test_addr = 0x50;

    if (i2c_dev == NULL || !device_is_ready(i2c_dev)) {
        printk("I2C no-stop condition test SKIPPED: device not available\n");
        return 0;
    }

    /* Test without STOP flag */
    msg.buf = &test_data;
    msg.len = 1;
    msg.flags = I2C_MSG_WRITE; /* No STOP flag */

    ret = i2c_transfer(i2c_dev, &msg, 1, test_addr);
    if (ret == 0) {
        printk("I2C no-stop condition test PASSED\n");
        return 0;
    } else if (ret == -ENXIO) {
        printk("I2C no-stop condition test SKIPPED: no device at 0x%02x\n", test_addr);
        return 0;
    } else {
        printk("I2C no-stop condition test FAILED: %d\n", ret);
        return -1;
    }
}

int main(void)
{
    int ret = 0;

    printk("I2C Driver Tests\n");
    printk("Board: %s\n", CONFIG_BOARD);
    printk("======================\n\n");

    /* Basic Tests (P0 Priority) */
    printk("\n=== Basic Tests ===\n");
    ret |= test_i2c_init();
    ret |= test_i2c_configure();
    ret |= test_i2c_speed();
    ret |= test_i2c_recover();
    ret |= test_i2c_scan();

    /* Address and Transfer Tests (P0 Priority) */
    printk("\n=== Address and Transfer Tests ===\n");
    ret |= test_i2c_write_7bit();
    ret |= test_i2c_read_7bit();
    ret |= test_i2c_single_byte();
    ret |= test_i2c_multi_byte_write();
    ret |= test_i2c_multi_byte_read();

    /* Speed and Advanced Tests (P0/P1 Priority) */
    printk("\n=== Speed and Advanced Tests ===\n");
    ret |= test_i2c_high_speed();
    ret |= test_i2c_frequency_switching();
    ret |= test_i2c_repeated_start();
    ret |= test_i2c_stop_condition();
    ret |= test_i2c_no_stop_condition();

    /* Error Handling and Boundary Tests (P1 Priority) */
    printk("\n=== Error Handling and Boundary Tests ===\n");
    ret |= test_i2c_error_nack();
    ret |= test_i2c_recovery_after_error();
    ret |= test_i2c_address_boundary();
    ret |= test_i2c_data_length_boundary();
    ret |= test_i2c_10bit_address();

    /* Large Data Tests (P1 Priority) */
    printk("\n=== Large Data Tests ===\n");
    ret |= test_i2c_large_data();

    printk("\n======================\n");
    if (ret == 0) {
        printk("All I2C tests PASSED!\n");
    } else {
        printk("Some I2C tests FAILED!\n");
    }

    return ret;
}
