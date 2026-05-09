/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file sd file system
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <fs/fs_ext.h>
#include <zephyr/logging/log.h>
#include <sdfs.h>

LOG_MODULE_REGISTER(sdfs_samples, LOG_LEVEL_INF);

// static const char * const sd_fs_volume_names[] = {
// #ifdef CONFIG_SPINAND_ACTS
// 	 "/NAND:A", "/NAND:K", "/NAND:C", "/NAND:B",
// #elif CONFIG_BOARD_EMMCBOOT
// 	"/SD:A", "/SD:K", "/SD:C", "/SD:B"
// #elif CONFIG_SDFS_NOR_NOT_XIP
// 	"/NOR:A", "/NOR:K", "/NOR:C", "/NOR:B"
// #elif CONFIG_DISK_ACCESS_SD
// 	"/SD:A", "/SD:K", "/SD:C", "/SD:B"
// #else
// 	"/DNOR:A", "/DNOR:K", "/DNOR:C", "/DNOR:B"
// #endif
// };


#define SDFS_PART_A         "/NOR:A"
#define SDFS_PART_D         "/NOR:D"
#define SDFS_PART_F         "/NOR:F"	//invalid PART
#define SDFS_PART_K         "/NOR:K"

#define SDFS_PART_B         "/SD:B"
#define SDFS_PART_E         "/SD:E"
#define SDFS_PART_G         "/SD:G"	    //invalid PART
#define SDFS_PART_L         "/SD:L"

static const char * const sd_fs_volume_names[] = {
#if defined(CONFIG_HAL_BOARD_ATS3231L_DVB_EXT_NOR)
	SDFS_PART_A, SDFS_PART_D, SDFS_PART_F, SDFS_PART_K
#elif defined(CONFIG_HAL_BOARD_ATS3231L_DVB_DATAEMMC)
	SDFS_PART_B, SDFS_PART_E, SDFS_PART_G, SDFS_PART_L
#endif
};

#define SDFS_FILE         "sdfs.txt"
#if defined(CONFIG_HAL_BOARD_ATS3231L_DVB_EXT_NOR)
#define SDFS_FILE_A         SDFS_PART_A"/sdfs_a.txt"
#define SDFS_FILE_D         SDFS_PART_D"/sdfs_d.txt"
#define SDFS_FILE_F         SDFS_PART_F"/sdfs_f.txt"
#define SDFS_FILE_K         SDFS_PART_K"/sdfs_k.txt"
#elif defined(CONFIG_HAL_BOARD_ATS3231L_DVB_DATAEMMC)
#define SDFS_FILE_B         SDFS_PART_B"/sdfs_b.txt"
#define SDFS_FILE_E         SDFS_PART_E"/sdfs_e.txt"
#define SDFS_FILE_G         SDFS_PART_G"/sdfs_g.txt"
#define SDFS_FILE_L         SDFS_PART_L"/sdfs_l.txt"
#endif

static const char * const sd_fs_file_name[] = {
#if defined(CONFIG_HAL_BOARD_ATS3231L_DVB_EXT_NOR)
	SDFS_FILE_A, SDFS_FILE_D, SDFS_FILE_F, SDFS_FILE_K
#elif defined(CONFIG_HAL_BOARD_ATS3231L_DVB_DATAEMMC)
	SDFS_FILE_B, SDFS_FILE_E, SDFS_FILE_G, SDFS_FILE_L
#endif
};

static struct fs_mount_t sdfs_mp;

#define SD_FILE_BUF_SIZE	256
static uint8_t file_buf[SD_FILE_BUF_SIZE];

static int sd_load(const char *filename, void *dst)
{
	struct sd_file *sdf;
	int ret;
	int len;

	sdf = sd_fopen(filename);
	if (!sdf) {
		return -EINVAL;
	}

	len = sdf->size;
	if (len > SD_FILE_BUF_SIZE)
		len = SD_FILE_BUF_SIZE;
	ret = sd_fread(sdf, dst, len);
	LOG_INF("%s size: %d, load: %d\n", filename, len, ret);

	if (ret == len) {
		ret = 0;
	} else {
		LOG_WRN("sd_load %s failed!\n", filename);
		ret = -EINVAL;
	}
	
	sd_fclose(sdf);
	return ret;
}

static int sdfs_load(const char *filename, void *dst)
{
	struct fs_file_t zfile;
	int ret;
	off_t len;

	fs_file_t_init(&zfile);

	if (fs_open(&zfile, filename, FS_O_READ)) {
		 return -EINVAL;
	}

	fs_seek(&zfile, 0, FS_SEEK_END);
	len = fs_tell(&zfile);
	if (len > SD_FILE_BUF_SIZE)
		len = SD_FILE_BUF_SIZE;

	fs_seek(&zfile, 0, FS_SEEK_SET);
	ret = fs_read(&zfile, dst, len);
	LOG_INF("%s size: %ld, load: %d\n", filename, len, ret);

	if (ret == len) {
		ret = 0;
	} else {
		LOG_WRN("sdfs load %s failed!\n", filename);
		ret = -EINVAL;
	}
	
	fs_close(&zfile);
	return ret;
}

int main(void)
{
	int i;
	int res = 0;
	struct fs_mount_t *mp = NULL;

#if CONFIG_HAL_BOARD_ATS3231L_DVB_DATAEMMC
	extern int disk_access_init(const char *pdrv);
	if (disk_access_init("SD") != 0) {
		printk("Storage init ERROR!\n");
	}
#endif

	/* load file from fw0_sdfs */

	LOG_INF("==========load [%s] with [sd_fopen/read/close] ==========\n", SDFS_FILE);
	sd_load(SDFS_FILE, file_buf);

	for (i = 0; i < ARRAY_SIZE(sd_fs_volume_names); i++) {

		mp = &sdfs_mp;
		mp->type = FS_SDFS;
		mp->mnt_point = sd_fs_volume_names[i];

		LOG_INF("==========fs_mount [%s]==========\n", sd_fs_volume_names[i]);
		res = fs_mount(mp);
		if (res != 0) {
			LOG_WRN("fs (%s) mount failed (%d)", sd_fs_volume_names[i], res);
		} else {
			/* load file from sdfs mount point */

			LOG_INF("==========load [%s] with [fs_open/seek/tell/read/close]==========\n", sd_fs_file_name[i]);
			sdfs_load(sd_fs_file_name[i], file_buf);

			LOG_INF("==========fs_unmount [%s]==========\n", sd_fs_volume_names[i]);
			res = fs_unmount(mp);
			if (res != 0) {
				LOG_WRN("fs (%s) unmount failed (%d)", sd_fs_volume_names[i], res);
			}
		}
	}

	return res;
}
