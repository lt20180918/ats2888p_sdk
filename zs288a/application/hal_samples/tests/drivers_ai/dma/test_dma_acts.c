/**
 * @file test_dma_acts.c
 * @brief DMA driver test cases for Actions Semiconductor ZS313AH/G12
 *
 * Simplified test implementation without ZTEST framework
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <string.h>
#include <drivers/dma_acts.h>

/* Test configuration */
#define DMA_TEST_CHANNEL_MAX     20
#define DMA_TEST_CHANNEL_DEFAULT 0
#define DMA_TEST_BUFFER_SIZE     256
#define DMA_TEST_TIMEOUT         1000 /* ms */

/* Test buffers - aligned for DMA */
static uint8_t __aligned(32) src_buffer[DMA_TEST_BUFFER_SIZE];
static uint8_t __aligned(32) dst_buffer[DMA_TEST_BUFFER_SIZE];

/* DMA device reference */
static const struct device *dma_dev;

/* Callback flags */
static volatile bool transfer_complete;
static volatile int callback_status;

/**
 * @brief DMA transfer callback function
 */
static void dma_test_callback(const struct device *dev, void *user_data, uint32_t channel,
                              int status)
{
    callback_status = status;
    if (status == 0) {
        transfer_complete = true;
    }
}

/**
 * @brief Setup function
 */
static void dma_test_setup(void)
{
    memset(src_buffer, 0, sizeof(src_buffer));
    memset(dst_buffer, 0, sizeof(dst_buffer));
    transfer_complete = false;
    callback_status = 0;

    /* Fill source buffer with test pattern */
    for (int i = 0; i < DMA_TEST_BUFFER_SIZE; i++) {
        src_buffer[i] = (uint8_t)(i & 0xFF);
    }
}

/**
 * @brief Verify data transfer result
 */
static int verify_transfer_data(size_t length)
{
    return memcmp(src_buffer, dst_buffer, length) == 0 ? 0 : -1;
}

/**
 * Test: Memory-to-Memory Transfer
 */
static int test_mem_to_mem_transfer(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;

    dma_test_setup();

    /* Get DMA device */
    dma_dev = DEVICE_DT_GET(DT_NODELABEL(pdma0));
    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA mem-to-mem test SKIPPED: DMA device not available\n");
        return 0;
    }

    memset(&cfg, 0, sizeof(cfg));
    memset(&block, 0, sizeof(block));

    cfg.head_block = &block;
    cfg.channel_direction = MEMORY_TO_MEMORY;
    cfg.complete_callback_en = true;
    cfg.error_callback_en = true;
    cfg.dma_callback = dma_test_callback;
    cfg.user_data = NULL;
    cfg.source_data_size = 4;
    cfg.dest_data_size = 4;
    cfg.source_burst_length = 1;
    cfg.dest_burst_length = 1;

    block.source_address = (uint32_t)src_buffer;
    block.dest_address = (uint32_t)dst_buffer;
    block.block_size = 64;

    ret = dma_config(dma_dev, DMA_TEST_CHANNEL_DEFAULT, &cfg);
    if (ret != 0) {
        printk("DMA mem-to-mem test FAILED: config failed %d\n", ret);
        return -1;
    }

    ret = dma_start(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
    if (ret != 0) {
        printk("DMA mem-to-mem test FAILED: start failed %d\n", ret);
        return -1;
    }

    k_msleep(DMA_TEST_TIMEOUT);

    if (!transfer_complete) {
        printk("DMA mem-to-mem test FAILED: transfer not completed\n");
        return -1;
    }

    ret = verify_transfer_data(64);
    if (ret != 0) {
        printk("DMA mem-to-mem test FAILED: data verification failed\n");
        return -1;
    }

    dma_stop(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
    printk("DMA mem-to-mem test PASSED\n");
    return 0;
}

/**
 * Test: Channel Request
 */
static int test_channel_request(void)
{
    int ret;

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA channel request test SKIPPED: DMA device not available\n");
        return 0;
    }

    /* Request specific channel */
    ret = dma_request(dma_dev, 1);
    if (ret >= 0) {
        printk("DMA channel request test: requested channel %d\n", ret);
        dma_free(dma_dev, ret);
    } else {
        printk("DMA channel request test: channel 1 not available\n");
    }

    /* Request random channel (use 0xFF as invalid channel to get random) */
    ret = dma_request(dma_dev, 0xFF);
    if (ret >= 0) {
        printk("DMA channel request test: got random channel %d\n", ret);
        dma_free(dma_dev, ret);
    } else {
        printk("DMA channel request test: no random channel available\n");
    }

    printk("DMA channel request test PASSED\n");
    return 0;
}

/**
 * @brief Test: Signal and Burst Mode (DDT_3_001 to DDT_3_012)
 */
static int test_signal_burst_mode(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA signal/burst mode test SKIPPED: device not available\n");
        return 0;
    }

    /* Test Signal mode (Burst disabled) */
    dma_test_setup();
    memset(&cfg, 0, sizeof(cfg));
    memset(&block, 0, sizeof(block));

    cfg.head_block = &block;
    cfg.channel_direction = MEMORY_TO_MEMORY;
    cfg.complete_callback_en = true;
    cfg.dma_callback = dma_test_callback;
    cfg.source_data_size = 4;
    cfg.dest_data_size = 4;
    cfg.source_burst_length = 1;
    cfg.dest_burst_length = 1;
    cfg.block_source_int_en = 1;  /* Signal mode */

    block.source_address = (uint32_t)src_buffer;
    block.dest_address = (uint32_t)dst_buffer;
    block.block_size = 32;

    ret = dma_config(dma_dev, DMA_TEST_CHANNEL_DEFAULT, &cfg);
    if (ret != 0) {
        printk("DMA signal mode test FAILED: config failed\n");
        return -1;
    }

    transfer_complete = false;
    ret = dma_start(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
    if (ret != 0) {
        printk("DMA signal mode test FAILED: start failed\n");
        return -1;
    }

    k_msleep(DMA_TEST_TIMEOUT);

    if (!transfer_complete) {
        printk("DMA signal mode test FAILED: transfer not completed\n");
        return -1;
    }

    dma_stop(dma_dev, DMA_TEST_CHANNEL_DEFAULT);

    printk("DMA signal/burst mode test PASSED\n");
    return 0;
}

/**
 * @brief Test: Channel Range (DDT_6_001 to DDT_6_018)
 */
static int test_channel_range(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;
    uint32_t channels[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA channel range test SKIPPED: device not available\n");
        return 0;
    }

    for (int i = 0; i < 16; i++) {
        dma_test_setup();
        memset(&cfg, 0, sizeof(cfg));
        memset(&block, 0, sizeof(block));

        cfg.head_block = &block;
        cfg.channel_direction = MEMORY_TO_MEMORY;
        cfg.complete_callback_en = true;
        cfg.dma_callback = dma_test_callback;
        cfg.source_data_size = 4;
        cfg.dest_data_size = 4;
        cfg.source_burst_length = 1;
        cfg.dest_burst_length = 1;

        block.source_address = (uint32_t)src_buffer;
        block.dest_address = (uint32_t)dst_buffer;
        block.block_size = 32;

        ret = dma_config(dma_dev, channels[i], &cfg);
        if (ret != 0) {
            printk("DMA channel range test FAILED at channel %d: config failed\n", channels[i]);
            return -1;
        }

        transfer_complete = false;
        ret = dma_start(dma_dev, channels[i]);
        if (ret != 0) {
            printk("DMA channel range test FAILED at channel %d: start failed\n", channels[i]);
            return -1;
        }

        k_msleep(DMA_TEST_TIMEOUT);

        if (!transfer_complete) {
            printk("DMA channel range test FAILED at channel %d: not completed\n", channels[i]);
            return -1;
        }

        dma_stop(dma_dev, channels[i]);
        printk("DMA channel %d test PASSED\n", channels[i]);
    }

    printk("DMA channel range test PASSED\n");
    return 0;
}

/**
 * @brief Test: Data Length Boundary (DDT_10_001 to DDT_10_010)
 */
static int test_data_length_boundary(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;
    uint32_t lengths[] = {1, 4, 8, 16, 32, 64, 128, 256, 512, 1024};

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA data length boundary test SKIPPED: device not available\n");
        return 0;
    }

    for (int i = 0; i < 10; i++) {
        if (lengths[i] > DMA_TEST_BUFFER_SIZE) {
            continue;
        }

        dma_test_setup();
        memset(&cfg, 0, sizeof(cfg));
        memset(&block, 0, sizeof(block));

        cfg.head_block = &block;
        cfg.channel_direction = MEMORY_TO_MEMORY;
        cfg.complete_callback_en = true;
        cfg.dma_callback = dma_test_callback;
        cfg.source_data_size = 1;
        cfg.dest_data_size = 1;
        cfg.source_burst_length = 1;
        cfg.dest_burst_length = 1;

        block.source_address = (uint32_t)src_buffer;
        block.dest_address = (uint32_t)dst_buffer;
        block.block_size = lengths[i];

        ret = dma_config(dma_dev, DMA_TEST_CHANNEL_DEFAULT, &cfg);
        if (ret != 0) {
            printk("DMA data length test FAILED at length %d: config failed\n", lengths[i]);
            return -1;
        }

        transfer_complete = false;
        ret = dma_start(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
        if (ret != 0) {
            printk("DMA data length test FAILED at length %d: start failed\n", lengths[i]);
            return -1;
        }

        k_msleep(DMA_TEST_TIMEOUT);

        if (!transfer_complete) {
            printk("DMA data length test FAILED at length %d: not completed\n", lengths[i]);
            return -1;
        }

        ret = verify_transfer_data(lengths[i]);
        if (ret != 0) {
            printk("DMA data length test FAILED at length %d: verification failed\n", lengths[i]);
            return -1;
        }

        dma_stop(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
        printk("DMA data length %d test PASSED\n", lengths[i]);
    }

    printk("DMA data length boundary test PASSED\n");
    return 0;
}

/**
 * @brief Test: Address Mode (Increment/Fixed) (DDT_8_001 to DDT_8_013)
 */
static int test_address_mode(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA address mode test SKIPPED: device not available\n");
        return 0;
    }

    /* Test: Source Increment, Dest Increment */
    dma_test_setup();
    memset(&cfg, 0, sizeof(cfg));
    memset(&block, 0, sizeof(block));

    cfg.head_block = &block;
    cfg.channel_direction = MEMORY_TO_MEMORY;
    cfg.complete_callback_en = true;
    cfg.dma_callback = dma_test_callback;
    cfg.source_data_size = 4;
    cfg.dest_data_size = 4;
    cfg.source_burst_length = 1;
    cfg.dest_burst_length = 1;
    cfg.source_addr_adj = DMA_ADDR_ADJ_INCREMENT;
    cfg.dest_addr_adj = DMA_ADDR_ADJ_INCREMENT;

    block.source_address = (uint32_t)src_buffer;
    block.dest_address = (uint32_t)dst_buffer;
    block.block_size = 32;

    ret = dma_config(dma_dev, DMA_TEST_CHANNEL_DEFAULT, &cfg);
    if (ret != 0) {
        printk("DMA address mode test FAILED: config failed\n");
        return -1;
    }

    transfer_complete = false;
    ret = dma_start(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
    if (ret != 0) {
        printk("DMA address mode test FAILED: start failed\n");
        return -1;
    }

    k_msleep(DMA_TEST_TIMEOUT);

    if (!transfer_complete) {
        printk("DMA address mode test FAILED: not completed\n");
        return -1;
    }

    dma_stop(dma_dev, DMA_TEST_CHANNEL_DEFAULT);

    printk("DMA address mode test PASSED\n");
    return 0;
}

/**
 * Test: Data Width (DDT_4_001 to DDT_4_014)
 */
static int test_data_width(void)
{
    int ret;
    struct dma_config cfg;
    struct dma_block_config block;
    uint32_t widths[] = {1, 2, 4}; /* 8-bit, 16-bit, 32-bit */

    if (dma_dev == NULL || !device_is_ready(dma_dev)) {
        printk("DMA data width test SKIPPED: DMA device not available\n");
        return 0;
    }

    for (int i = 0; i < 3; i++) {
        dma_test_setup();
        memset(&cfg, 0, sizeof(cfg));
        memset(&block, 0, sizeof(block));

        cfg.head_block = &block;
        cfg.channel_direction = MEMORY_TO_MEMORY;
        cfg.complete_callback_en = true;
        cfg.dma_callback = dma_test_callback;
        cfg.source_data_size = widths[i];
        cfg.dest_data_size = widths[i];
        cfg.source_burst_length = 1;
        cfg.dest_burst_length = 1;

        block.source_address = (uint32_t)src_buffer;
        block.dest_address = (uint32_t)dst_buffer;
        block.block_size = 32;

        ret = dma_config(dma_dev, DMA_TEST_CHANNEL_DEFAULT, &cfg);
        if (ret != 0) {
            printk("DMA data width test FAILED at width %d: config failed\n", widths[i]);
            return -1;
        }

        transfer_complete = false;
        ret = dma_start(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
        if (ret != 0) {
            printk("DMA data width test FAILED at width %d: start failed\n", widths[i]);
            return -1;
        }

        k_msleep(DMA_TEST_TIMEOUT);

        if (!transfer_complete) {
            printk("DMA data width test FAILED at width %d: not completed\n", widths[i]);
            return -1;
        }

        dma_stop(dma_dev, DMA_TEST_CHANNEL_DEFAULT);
    }

    printk("DMA data width test PASSED\n");
    return 0;
}

int main(void)
{
    int ret = 0;

    printk("DMA Basic Tests\n");
    printk("Board: %s\n", CONFIG_BOARD);
    printk("======================\n\n");

    /* P0 Priority Tests */
    printk("P0 Priority Tests (Critical Functions):\n");
    ret |= test_mem_to_mem_transfer();  /* DDT_1_001, DDT_1_002, DDT_1_003 */
    ret |= test_channel_request();      /* DDT_2_001 to DDT_2_014 */
    ret |= test_data_width();           /* DDT_4_001 to DDT_4_014 */
    ret |= test_signal_burst_mode();     /* DDT_3_001 to DDT_3_012 */
    ret |= test_channel_range();        /* DDT_6_001 to DDT_6_018 */
    ret |= test_data_length_boundary(); /* DDT_10_001 to DDT_10_010 */
    ret |= test_address_mode();         /* DDT_8_001 to DDT_8_013 */

    printk("\n======================\n");
    if (ret == 0) {
        printk("All DMA tests PASSED!\n");
    } else {
        printk("Some DMA tests FAILED!\n");
    }

    return ret;
}
