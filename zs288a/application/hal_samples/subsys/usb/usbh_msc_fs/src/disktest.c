/*
 * Copyright (c) 2025 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/random/random.h>

LOG_MODULE_REGISTER(usbh_disk_demo, LOG_LEVEL_INF);

#define MAX_DISKS       2 // 最大支持磁盘数量
#define MIN_BLOCK_SIZE  512
#define MAX_BLOCK_SIZE  32768
#define THREAD_PRIORITY 5
#define STACK_SIZE      (68 * 1024)

// 每个磁盘的独立状态
struct disk_ctx {
    char name[16];          // 磁盘名称（如 "USB0"）
    struct k_thread thread; // 测试线程
    k_tid_t thread_id;      // 线程ID
    bool running;           // 运行标志
};

// 静态分配磁盘上下文数组
static struct disk_ctx disk_instances[MAX_DISKS] = {0};
static K_THREAD_STACK_ARRAY_DEFINE(thread_stacks, MAX_DISKS, STACK_SIZE);

// 线程函数（带磁盘上下文）
void disk_test_thread(void *ctx_ptr, void *unused1, void *unused2)
{
    struct disk_ctx *ctx = (struct disk_ctx *)ctx_ptr;
    uint32_t counts = (uint32_t)unused1;
    uint32_t times = 0;
    uint32_t sector_size = 0, sector_count = 0;

    int ret;
    uint8_t read_buf[MAX_BLOCK_SIZE] __aligned(8);
    uint8_t write_buf[MAX_BLOCK_SIZE] __aligned(8);

    // 获取磁盘信息
    if ((ret = disk_access_ioctl(ctx->name, DISK_IOCTL_GET_SECTOR_SIZE, &sector_size)) != 0 ||
        (ret = disk_access_ioctl(ctx->name, DISK_IOCTL_GET_SECTOR_COUNT, &sector_count)) != 0) {
        LOG_ERR("%s: Failed to get disk info: %d", ctx->name, ret);
        return;
    }

    LOG_INF("%s: Sector size=%u, Sectors=%u", ctx->name, sector_size, sector_count);

    while (ctx->running && disk_access_status(ctx->name) == 0 && (times <= counts)) {
        times++;
        k_msleep(1);
        // 随机块大小（512B-32KB，且扇区对齐）
        size_t block_size = MIN_BLOCK_SIZE << (sys_rand32_get() % 7);
        uint32_t sectors = block_size / sector_size;

        // 生成随机起始扇区（保留前1%）
        uint32_t start_sector = 1 + (sys_rand32_get() % 100);

        // 填充随机数据
        for (size_t i = 0; i < block_size; i++) {
            write_buf[i] = (uint8_t)sys_rand32_get();
        }

        // 写入数据
        if ((ret = disk_access_write(ctx->name, write_buf, start_sector, sectors)) != 0) {
            LOG_ERR("%s: Write failed (sector=%u): %d", ctx->name, start_sector, ret);
            continue;
        }

        // 读取并验证
        if ((ret = disk_access_read(ctx->name, read_buf, start_sector, sectors)) != 0 ||
            memcmp(write_buf, read_buf, block_size) != 0) {
            LOG_ERR("%s: Verify failed (size=%zu)", ctx->name, block_size);
        } else {
            LOG_INF("%s: Verified %zu bytes", ctx->name, block_size);
        }
    }
    ctx->running = false;
    ctx->thread_id = NULL;
    LOG_INF("%s: Test %d times", ctx->name, times);
}

// 挂载Hook
void start_disk_test(const char *diskname, uint32_t counts)
{
    // 查找空闲的磁盘槽位
    struct disk_ctx *ctx = NULL;
    for (int i = 0; i < MAX_DISKS; i++) {
        if (disk_instances[i].thread_id == NULL) {
            ctx = &disk_instances[i];
            break;
        }
    }
    if (!ctx) {
        LOG_ERR("No available slot for disk %s", diskname);
        return;
    }

    memset(ctx, 0, sizeof(*ctx)); // 重置上下文

    // 初始化磁盘
    strncpy(ctx->name, diskname, sizeof(ctx->name) - 1);
    if (disk_access_init(diskname) != 0) {
        LOG_ERR("%s: Init failed", diskname);
        return;
    }

    if (disk_access_status(diskname) != 0) {
        LOG_ERR("%s: disk status not ok", diskname);
        return;
    }

    int idx = 0;
    if (strcmp(ctx->name, "USB2") == 0) {
        idx = 1;
    }

    // 启动测试线程
    ctx->running = true;
    // ctx->thread_id = (void *)1;
    ctx->thread_id = k_thread_create(&ctx->thread,
                                     thread_stacks[idx], // 使用预分配的栈空间
                                     STACK_SIZE, disk_test_thread, ctx, (void *)counts, NULL,
                                     THREAD_PRIORITY, 0, K_NO_WAIT);
    return;
}

void stop_disk_test(const char *diskname)
{
    struct disk_ctx *ctx = NULL;
    for (int i = 0; i < MAX_DISKS; i++) {
        if (strcmp(diskname, disk_instances[i].name) == 0) {
            ctx = &disk_instances[i];
        }
    }
    if (!ctx) {
        LOG_ERR("No available slot for disk %s", diskname);
        return;
    }
    LOG_INF("%s: stoping test thread", ctx->name);
    ctx->running = false;
}