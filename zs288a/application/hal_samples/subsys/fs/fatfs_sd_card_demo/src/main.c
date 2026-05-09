/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include <stdlib.h>
#include <string.h>

#define SDCARD_FS_TEST       1
#define SDCARD_HOT_PLUG_TEST 1

#define TEST_NUM             20
static const char *disk_pdrv_test = "SD";

#if SDCARD_FS_TEST
static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {
	.type = FS_FATFS,
	.fs_data = &fat_fs,
};
static bool mount_flag = false;

/*
*  Note the fatfs library is able to mount only strings inside _VOLUME_STRS
*  in ffconf.h
*/
static const char *disk_mount_pt = "/SD:";
static int lsdir(const char *path)
{
	int res;
	struct fs_dir_t dirpoint;
	struct fs_dirent entry;

	dirpoint.dirp = NULL;
	dirpoint.mp = NULL;
	/* Verify fs_opendir() */
	res = fs_opendir(&dirpoint, path);
	if (res) {
		printk("Error opening dir %s [%d]\n", path, res);
		return res;
	}

	printk("\nListing dir %s ...\n", path);
	for (;;) {
		/* Verify fs_readdir() */
		res = fs_readdir(&dirpoint, &entry);

		/* entry.name[0] == 0 means end-of-dir */
		if (res || entry.name[0] == 0) {
			break;
		}

		if (entry.type == FS_DIR_ENTRY_DIR) {
			printk("[DIR ] %s\n", entry.name);
		} else {
			printk("[FILE] %s (size = %zu)\n",
				entry.name, entry.size);
		}
	}

	/* Verify fs_closedir() */
	fs_closedir(&dirpoint);

	return res;
}

FIL file;
char *file_name="/SD:/WRITE.TXT";
#define MAX_FILE_BUF 512
#define FILE_LEN_1M  2048

static int fs_test(void)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;

	fs_file_t_init(file);

	fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	for(int j = 0; j < FILE_LEN_1M; j++){
		for(int i = 0; i < MAX_FILE_BUF; i++){
			buff_file[i] = i%256;
		}

		fs_seek(file, j*MAX_FILE_BUF, FS_SEEK_SET);

		fs_write(file, buff_file, MAX_FILE_BUF);

		//fs_close(file);

		memset(buff_file_r, 0, MAX_FILE_BUF);

		//fs_open(file, file_name, FS_O_READ);

		fs_seek(file, j*MAX_FILE_BUF, FS_SEEK_SET);

		fs_read(file, buff_file_r, MAX_FILE_BUF);

		if(memcmp(buff_file, buff_file_r, MAX_FILE_BUF)){
			fs_close(file);
			printk("write and read are not the same. diff: %d, seq: %d\n", j, test_seq);
			return -1;
		}
	}

	fs_close(file);

	printk("fs write and read test ok, seq=%d\n", test_seq++);
	return 0;
}

#else
#define DISK_BUFF_SIZE  1024
#define BLOCK_SIZE      512
#define BLOCK_NUM       (DISK_BUFF_SIZE / BLOCK_SIZE)

static int disk_test(void)
{
	static __attribute__((aligned(4))) u8_t disk_buff[DISK_BUFF_SIZE]={0};
	static __attribute__((aligned(4))) u8_t disk_buff_r[DISK_BUFF_SIZE] = {0};
	static int  test_seq = 0;

	for (int i = 0; i < DISK_BUFF_SIZE; i++)
		disk_buff[i] = i%256;
	disk_access_write(disk_pdrv_test, disk_buff, 0, BLOCK_NUM);
	memset(disk_buff_r, 0x00, DISK_BUFF_SIZE);
	disk_access_read(disk_pdrv_test, disk_buff_r, 0, BLOCK_NUM);
	printk("\nread\n");
	for (int i = 0; i < DISK_BUFF_SIZE; i++)
		printk("%02x ", disk_buff_r[i]);
	printk("\nread complete\n");
	if(memcmp(disk_buff, disk_buff_r, DISK_BUFF_SIZE)){
		printk("disk write and read are not the same, seq=%d\n", test_seq);
		return -1;
	}

	printk("disk write and read test ok, seq=%d\n", test_seq++);
	return 0;
}
#endif

int main(void)
{
	int   ret;
	int   access_cnt = 0;
	int   ok_cnt = 0;

#if SDCARD_FS_TEST
	printk("go into the main test for fatfs: %s\n", disk_mount_pt);

	mp.mnt_point = disk_mount_pt;

	ret = fs_mount(&mp);
	if (ret == 0) {
		mount_flag = true;
	}

	lsdir(disk_mount_pt);
#else
	u64_t memory_size_mb;
	u32_t block_count;
	u32_t block_size;

	printk("go into the main test for disk: %s\n", disk_pdrv_test);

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
#endif

	do {
	#if SDCARD_HOT_PLUG_TEST
		if (disk_access_status(disk_pdrv_test) == 0) {
	#endif
			access_cnt++;
		#if SDCARD_FS_TEST
			if (!mount_flag) {
				ret = fs_mount(&mp);
				if (ret == 0) {
					printk("mount fs success\n");
					mount_flag = true;
				}
			} else {
				ret = fs_test();
				if (ret < 0) {
					printk("unmount fs\n");
					fs_unmount(&mp);
					mount_flag = false;
				}
			}
		#else
			ret = disk_test();
		#endif
			if (ret == 0) {
				ok_cnt++;
			}
	#if SDCARD_HOT_PLUG_TEST
		}
	#endif
		k_msleep(1000);
	} while (access_cnt < TEST_NUM);

	if (ok_cnt == TEST_NUM)
		printk("test over, the result: success\n");
	else
		printk("test over, the result: fail\n");

	while (1) {
		k_msleep(100);
	}
}

