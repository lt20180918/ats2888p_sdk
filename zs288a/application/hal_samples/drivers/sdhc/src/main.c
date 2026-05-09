/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include <stdlib.h>
#include <string.h>
#include <drivers/dvfs.h>
#include <drivers/sdhc_acts.h>
#include <soc.h>

#define DISK_BUFF_SIZE  2048
#define BLOCK_SIZE      512
#define BLOCK_NUM       (DISK_BUFF_SIZE / BLOCK_SIZE)
#if defined CONFIG_SOC_FALCON2
#define DELAYCHAIN_LEV  0x40
#define RDELAY_DEFAULT  0x28
#define WDELAY_DEFAULT  0x28
#else
#define DELAYCHAIN_LEV  0x10
#define RDELAY_DEFAULT  0xa
#define WDELAY_DEFAULT  0xa
#endif
#define RDELAY_LEV      DELAYCHAIN_LEV
#define WDELAY_LEV      DELAYCHAIN_LEV
#define TEST_LEN_1M     ((1024 * 1024) / DISK_BUFF_SIZE)
#define TEST_LEN_512K   ((512 * 1024) / DISK_BUFF_SIZE)
#define TEST_LEN_10M    ((1024 * 10 * 1024) / DISK_BUFF_SIZE)
#define TEST_LEN        TEST_LEN_512K

#define DVFS_NUM_LEVEL    DVFS_LEVEL_CNT
const uint32_t g_dvfs_sd[] = LEVELID_ARRAY;

uint32_t rdelay_ok[DVFS_NUM_LEVEL][(DELAYCHAIN_LEV + 31) / 32] = {0};
uint32_t wdelay_ok[DVFS_NUM_LEVEL][(DELAYCHAIN_LEV + 31) / 32] = {0};
uint16_t rdelay_volt[DVFS_NUM_LEVEL] = {0};
uint16_t wdelay_volt[DVFS_NUM_LEVEL] = {0};
uint8_t  rdelay_optimal[DVFS_NUM_LEVEL] = {0};
uint8_t  wdelay_optimal[DVFS_NUM_LEVEL] = {0};
bool  rdelay_success_flag[DVFS_NUM_LEVEL] = {0};
bool  wdelay_success_flag[DVFS_NUM_LEVEL] = {0};

const u8_t *disk_pdrv_test = "SD";
static __attribute__((aligned(4))) u8_t disk_buff[DISK_BUFF_SIZE] = {0};
static __attribute__((aligned(4))) u8_t disk_buff_r[DISK_BUFF_SIZE] = {0};

void sd_setup_delaychain(uint16_t rdelay, uint16_t wdelay)
{
#if DT_NODE_HAS_STATUS(DT_NODELABEL(mmc0), okay)
	const struct device *sdhc_dev = DEVICE_DT_GET(DT_NODELABEL(mmc0));
	sdhc_set_delaychain(sdhc_dev, rdelay, wdelay);
#else
	const struct device *sdhc_dev = DEVICE_DT_GET(DT_NODELABEL(mmc1));
#endif
	sdhc_set_delaychain(sdhc_dev, rdelay, wdelay);
}

static int disk_write(void)
{
	static int seq = 0;
	int ret;

	for(int j = 0; j < TEST_LEN; j++) {
		for (int i = 0; i < DISK_BUFF_SIZE; i++)
			disk_buff[i] = i%256;
		ret = disk_access_write(disk_pdrv_test, disk_buff, seq * BLOCK_NUM, BLOCK_NUM);
		if (ret < 0) {
			break;
		}
		/* 1. Ensure the fatfs structure(boot sector 0) completely destroyed if it has.
		 * 2. If it is partly destroyed, such as boot sector ok, fat entry or dir sector destroyed,
		 * it may effect file rw if the next sample is fatfs test.
		 */
		seq++;
	}

	return ret;
}

static int disk_read(void)
{
	static int seq = 0;
	int ret;

	for(int j = 0; j < TEST_LEN; j++) {
		memset(disk_buff_r, 0x00, DISK_BUFF_SIZE);
		ret = disk_access_read(disk_pdrv_test, disk_buff_r, seq++ * BLOCK_NUM, BLOCK_NUM);
		if (ret < 0) {
			break;
		}
	}

	return ret;
}

int main(void)
{
	int   ret;
	u64_t memory_size_mb;
	u32_t block_count;
	u32_t block_size;
	uint8_t min, max, first_flag;

	printk("go to scan %s delaychain test\n", disk_pdrv_test);

#if defined CONFIG_SOC_EAGLE
	dsp_dvfs_set_level(DVFS_LEVEL_S2, "dsp set lowest lev");
#endif

	dvfs_set_level(DVFS_LEVEL_S2, "cpu set lowest lev");

	if (disk_access_init(disk_pdrv_test) != 0) {
		printk("Storage init ERROR!\n");
	}

	if (disk_access_ioctl(disk_pdrv_test, DISK_IOCTL_GET_SECTOR_COUNT, &block_count)) {
		printk("Unable to get sector count\n");
	}
	printk("Block count %u\n", block_count);

	if (disk_access_ioctl(disk_pdrv_test, DISK_IOCTL_GET_SECTOR_SIZE, &block_size)) {
		printk("Unable to get sector size\n");
	}
	printk("Sector size %u\n", block_size);

	memory_size_mb = (u64_t)block_count * block_size;
	printk("Memory Size(MB) %u\n", (u32_t)memory_size_mb>>20);

	for (int n = 0; n < DVFS_NUM_LEVEL; n++) {
		dvfs_set_level(g_dvfs_sd[n], "");
		rdelay_volt[n] = soc_pmu_get_vdd_voltage(1);
		min = 0; max = 0; first_flag = 0;
		for (int i = 0; i < RDELAY_LEV; i++) {
			sd_setup_delaychain(i, WDELAY_DEFAULT);
			printk("begin to read, i=%d\n", i);
			ret = disk_read();
			if (ret == 0) {
				rdelay_ok[n][i/32] |= (1<<(i%32));
				max = i;
				if (first_flag == 0) {
					min = i;
					first_flag = 1;
				}
			} else {
				printk("rdelay=%d is not proper\n", i);
			}
		}
		rdelay_optimal[n] = (min + max) / 2;
		dvfs_unset_level(g_dvfs_sd[n], "");
	}

	for (int n = 0; n < DVFS_NUM_LEVEL; n++) {
		dvfs_set_level(g_dvfs_sd[n], "");
		wdelay_volt[n] = soc_pmu_get_vdd_voltage(1);
		min = 0; max = 0; first_flag = 0;
		for (int i = 0; i < WDELAY_LEV; i++) {
			sd_setup_delaychain(RDELAY_DEFAULT, i);
			printk("begin to write, i=%d\n", i);
			ret = disk_write();
			if (ret == 0) {
				wdelay_ok[n][i/32] |= (1<<(i%32));
				max = i;
				if (first_flag == 0) {
					min = i;
					first_flag = 1;
				}
			} else {
				printk("wdelay=%d is not proper\n", i);
			}
		}
		wdelay_optimal[n] = (min + max) / 2;
		dvfs_unset_level(g_dvfs_sd[n], "");
	}

	printk("\n");
	printk("vdd(mv)   rdelay ok(bit)   best rdelay         result\n");
	for (int n = 0; n < DVFS_NUM_LEVEL; n++) {
		printk("%d        %d              ", rdelay_volt[n], rdelay_optimal[n]);
		for (int i = (DELAYCHAIN_LEV + 31) / 32 - 1; i >= 0; i--) {
			if (rdelay_ok[n][i] != 0) {
				rdelay_success_flag[n] = true;
			}
			printk("%08x", rdelay_ok[n][i]);
		}
		if (!rdelay_success_flag[n]) {
			printk("    fail\n");
		} else {
			printk("    success\n");
		}
	}

	printk("\n");
	printk("vdd(mv)   wdelay ok(bit)   best wdelay         result\n");
	for (int n = 0; n < DVFS_NUM_LEVEL; n++) {
		printk("%d        %d              ", wdelay_volt[n], wdelay_optimal[n]);
		for (int i = (DELAYCHAIN_LEV + 31) / 32 - 1; i >= 0; i--) {
			if (wdelay_ok[n][i] != 0) {
				wdelay_success_flag[n] = true;
			}
			printk("%08x", wdelay_ok[n][i]);
		}
		if (!wdelay_success_flag[n]) {
			printk("    fail\n");
		} else {
			printk("    success\n");
		}
	}

	while (1) {
		k_msleep(100);
	}
}

