/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file file system  manager interface
 */

#include <os_common_api.h>
#include <mem_manager.h>
#include <fs_manager.h>


struct fs_volume {
	struct fs_mount_t *mp;
	uint8_t allocated : 1;	/* 0: buffer not allocated, 1: buffer allocated */
	uint8_t mounted : 1;	/* 0: volume not mounted, 1: volume mounted */
};

#ifdef CONFIG_SDFS_MANAGER

static const char * const sd_fs_volume_names[] = {
#ifdef CONFIG_SPINAND_ACTS
	 "/NAND:A", "/NAND:K", "/NAND:C", "/NAND:B",
#elif CONFIG_BOARD_EMMCBOOT
	"/SD:A", "/SD:K", "/SD:C", "/SD:B"
#elif CONFIG_SDFS_NOR_NOT_XIP
	"/NOR:A", "/NOR:B", "/NOR:C", "/NOR:K"
#elif CONFIG_DISK_ACCESS_SD
	"/SD:A", "/SD:K", "/SD:C", "/SD:B"
#else
	"/DNOR:A", "/DNOR:K", "/DNOR:C", "/DNOR:B"
#endif
};

static struct fs_volume sd_fs_volumes[ARRAY_SIZE(sd_fs_volume_names)] = {0};


/*sdfs文件挂载*/
static int _sdfs_file_system_init(void)
{
	int i;
	int res = 0;
	struct fs_mount_t *mp = NULL;

	for (i = 0; i < ARRAY_SIZE(sd_fs_volume_names); i++) {
		/* fs_manager_init() should be called only once */
		if (sd_fs_volumes[i].allocated == 1) {
			continue;
		}

		mp = mem_malloc(sizeof(struct fs_mount_t));
		if (mp == NULL) {
			goto malloc_failed;
		}

		mp->type = FS_SDFS;
		mp->mnt_point = sd_fs_volume_names[i];
		mp->fs_data = mem_malloc(sizeof(uint8_t));
		if (!mp->fs_data) {
			goto malloc_failed;
		}

		res = fs_mount(mp);
		if (res != 0) {
			SYS_LOG_INF("volume: (%s) init & mount failed", sd_fs_volume_names[i]);
			mem_free(mp);
		} else {
			SYS_LOG_INF("volume: (%s) init & mount succeeded", sd_fs_volume_names[i]);
			sd_fs_volumes[i].mp = mp;
			sd_fs_volumes[i].allocated = 1;
			sd_fs_volumes[i].mounted = 1;
		}
	}

	return res;
malloc_failed:
	SYS_LOG_ERR("malloc failed");
	if (mp) {
		mem_free(mp);
	}
	return -ENOMEM;
}
#endif

#if defined(CONFIG_FAT_MANAGER)
static const char * const fat_fs_disk_names[] = {
	"NOR", "NAND", "PSRAM", "USB", "SD", ""
};
/*zephyr文档有写，似乎默认情况下只支持这些挂载点*/
static const char * const fat_fs_volume_names[] = {
	"/NOR:", "/NAND:", "/PSRAM:", "/USB:", "/SD:", ""
};

static struct fs_volume fat_fs_volumes[FF_VOLUMES];

static int _fat_file_system_init(void)
{
	int i;
	int res = 0;
	struct fs_mount_t *mp = NULL;

	for (i = 0; i < DISK_MAX_NUM; i++) 
	{
		/* fs_manager_init() should be called only once */
		if (fat_fs_volumes[i].allocated == 1) {
			continue;
		}

		if (disk_access_init(fat_fs_disk_names[i]) != 0) {
			continue;
		}

		mp = mem_malloc(sizeof(struct fs_mount_t));
		if (mp == NULL) {
			goto malloc_failed;
		}

		mp->fs_data = mem_malloc(sizeof(FATFS));
		if (mp->fs_data == NULL) {
			goto malloc_failed;
		}
		mp->type = FS_FATFS;
		mp->mnt_point = fat_fs_volume_names[i];

		res = fs_mount(mp);
		if (res != FR_OK) {
			SYS_LOG_WRN("volume: (%s) init & mount failed", fat_fs_volume_names[i], res);
			mem_free(mp->fs_data);
			mem_free(mp);
		} else {
			SYS_LOG_INF("volume: (%s) init & mount succeeded", fat_fs_volume_names[i]);
			fat_fs_volumes[i].mp = mp;
			fat_fs_volumes[i].allocated = 1;
			fat_fs_volumes[i].mounted = 1;
		}
	}

	return res;
malloc_failed:
	SYS_LOG_ERR("malloc failed");
	if (mp) {
		if (mp->fs_data)
			mem_free(mp->fs_data);
		mem_free(mp);
	}
	return -ENOMEM;
}

static int fs_manager_get_volume(const uint8_t *volume_name)
{
	int index;

	for (index = 0; index < DISK_MAX_NUM; index++) {
		if (!strcmp(volume_name, fat_fs_volume_names[index])) {
			break;
		}
	}

	if (index >= DISK_MAX_NUM) {
		return -EINVAL;
	}

	if (fat_fs_volumes[index].allocated == 0) {
		return -EINVAL;
	}

	if (fat_fs_volumes[index].mounted == 0) {
		return -EINVAL;
	}

	return index;
}

/*挂载指定fat分区*/
int fs_manager_disk_init(const uint8_t *volume_name)
{
	int index, ret;
	struct fs_mount_t *mp = NULL;

	for (index = 0; index < DISK_MAX_NUM; index++) {
		if (!strcmp(volume_name, fat_fs_volume_names[index])) {
			break;
		}
	}
	
	printk("index: %d\n", index);
	if (index >= DISK_MAX_NUM) {
		return -EINVAL;
	}

	if (fat_fs_volumes[index].mounted) {
		SYS_LOG_INF("already mounted\n");
		return 0;
	}

	if (fat_fs_volumes[index].allocated == 0) {
		mp = mem_malloc(sizeof(struct fs_mount_t));
		if (mp == NULL) {
			goto malloc_failed;
		}

		mp->fs_data = mem_malloc(sizeof(FATFS));
		if (mp->fs_data == NULL) {
			goto malloc_failed;
		}
		mp->type = FS_FATFS;
		mp->mnt_point = fat_fs_volume_names[index];

		fat_fs_volumes[index].mp = mp;
		fat_fs_volumes[index].allocated = 1;
	}

	ret = fs_mount(fat_fs_volumes[index].mp);
	if (ret) {
		SYS_LOG_INF("fs (%s) init failed", volume_name);
	} else {
		SYS_LOG_INF("fs (%s) init success", volume_name);
		fat_fs_volumes[index].mounted = 1;
	}

	return ret;

malloc_failed:
	SYS_LOG_ERR("malloc failed");
	if (mp) {
		if (mp->fs_data)
			mem_free(mp->fs_data);
		mem_free(mp);
	}
	return -ENOMEM;
}

/*取消挂载指定fat分区*/
int fs_manager_disk_uninit(const uint8_t *volume_name)
{
	int index, ret;

	index = fs_manager_get_volume(volume_name);
	if (index < 0) {
		return 0;	/* maybe umounted */
	}

	ret = fs_unmount(fat_fs_volumes[index].mp);
	if (ret) {
		SYS_LOG_ERR("fs (%s) uninit failed (%d)", volume_name, ret);
		return ret;
	}

	fat_fs_volumes[index].mounted = 0;

	return 0;
}

/*检查对应fat文件是否已经挂载*/
int fs_manager_get_volume_state(const uint8_t *volume_name)
{
	if (fs_manager_get_volume(volume_name) < 0) {
		return 0;
	}

	return 1;
}

/*获取指定fat分区剩余容量*/
int fs_manager_get_free_capacity(const uint8_t *volume_name)
{
	struct fs_statvfs stat;
	int ret;

	if (fs_manager_get_volume(volume_name) < 0) {
		return 0;
	}

	ret = fs_statvfs(volume_name, &stat);
	if (ret) {
		SYS_LOG_ERR("Error [%d]", ret);
		ret = 0;
	} else {
		ret = ((long long)stat.f_frsize * stat.f_bfree) / 1024 / 1024;
		SYS_LOG_INF("total %d Mbytes", ret);
	}

	return ret;
}

/*获取指定fat分区总容量*/
int fs_manager_get_total_capacity(const uint8_t *volume_name)
{
	struct fs_statvfs stat;
	int ret;

	if (fs_manager_get_volume(volume_name) < 0) {
		return 0;
	}

	ret = fs_statvfs(volume_name, &stat);
	if (ret) {
		SYS_LOG_ERR("Error [%d]", ret);
		ret = 0;
	} else {
		ret = ((long long)stat.f_frsize * stat.f_blocks) / 1024 / 1024;
		SYS_LOG_INF("total %d Mbytes", ret);
	}

	return ret;
}

int fs_manager_get_fsinfo(const uint8_t *volume_name, FATFS** fatfs)
{
	int index;

	for (index = 0; index < DISK_MAX_NUM; index++) {
		if (!strcmp(volume_name, fat_fs_volume_names[index])) {
			break;
		}
	}

	if (index >= DISK_MAX_NUM) {
		return -EINVAL;
	}

	if (fat_fs_volumes[index].mp->fs_data) {
		*fatfs = fat_fs_volumes[index].mp->fs_data;
	}
	return 0;
}
#endif

int fs_manager_init(void)
{
	int res = 0;

	#ifdef CONFIG_SDFS_MANAGER
	res = _sdfs_file_system_init();
	#endif
	
	#if defined(CONFIG_FAT_MANAGER)
	res = _fat_file_system_init();
	#endif
	
	return res;
}

