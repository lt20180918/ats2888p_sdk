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

#define TASK_STACK_SIZE    2048
#define PRIORITY           2
#define MAX_THREAD_RW_NUM  5
#define MAX_FILE_BUF       (512 * 4)
#define SIZE_1M_BYTES      (1024 * 1024)
#define FILE_LEN_1M        (SIZE_1M_BYTES / MAX_FILE_BUF)
#define TEST_CNT           10

static struct k_thread thread_id[MAX_THREAD_RW_NUM];
static const char *disk_mount_pt = "/SD:";
static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {
	.type = FS_FATFS,
	.fs_data = &fat_fs,
};
K_THREAD_STACK_DEFINE(thread_rw_stack, TASK_STACK_SIZE * MAX_THREAD_RW_NUM);
K_THREAD_STACK_DEFINE(thread_status_stack, TASK_STACK_SIZE);

#define THREAD_RW_CREATE(n)       k_thread_create(&thread_id[n], &thread_rw_stack[n*TASK_STACK_SIZE], TASK_STACK_SIZE,\
		                                          fs_rw_thread##n, NULL, NULL, NULL, PRIORITY,\
		                                          0, K_FOREVER);
#define THREAD_RW_CREATE_ALL()    {THREAD_RW_CREATE(0);\
								   THREAD_RW_CREATE(1);\
								   THREAD_RW_CREATE(2);\
								   THREAD_RW_CREATE(3);\
								   THREAD_RW_CREATE(4);}

static int fs_test(uint8_t thread_no, uint8_t test_seq, struct fs_file_t *file, u8_t *buff_file, u8_t *buff_file_r)
{
	for(int j = 0; j < FILE_LEN_1M; j++){
		for(int i = 0; i < MAX_FILE_BUF; i++){
			buff_file[i] = i%256;
		}

		fs_seek(file, j*MAX_FILE_BUF + test_seq * SIZE_1M_BYTES, FS_SEEK_SET);

		fs_write(file, buff_file, MAX_FILE_BUF);

		//fs_close(file);

		memset(buff_file_r, 0, MAX_FILE_BUF);

		//fs_open(file, file_name, FS_O_READ);

		fs_seek(file, j*MAX_FILE_BUF + test_seq * SIZE_1M_BYTES, FS_SEEK_SET);

		fs_read(file, buff_file_r, MAX_FILE_BUF);

		if(memcmp(buff_file, buff_file_r, MAX_FILE_BUF)){
			fs_close(file);
			printk("write and read are not the same. diff: %d, seq: %d\n", j, test_seq);
			return -1;
		}
	}

	printk("fs write and read test ok, thread_no=%d, seq=%d\n", thread_no, test_seq);
	return 0;
}

void fs_rw_thread0(void *unused1, void *unused2, void *unused3)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;
	int ret;
	bool rw_test_flag = true;

	fs_file_t_init(file);

	fs_open(file, "/SD:/test0.txt", FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	while (1) {
		ret = fs_test(0, test_seq, file, buff_file, buff_file_r);
		if (ret) {
			rw_test_flag = false;
			printk("fs rw thread0 test err\n");
			break;
		}
		if (++test_seq >= TEST_CNT) {
			fs_close(file);
			break;
		}
	}
	printk("quit thread0\n");
	if (rw_test_flag)
		printk("thread0: success\n");
	else
		printk("thread0: fail\n");
}

void fs_rw_thread1(void *unused1, void *unused2, void *unused3)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;
	int ret;
	bool rw_test_flag = true;

	fs_file_t_init(file);

	fs_open(file, "/SD:/test1.txt", FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	while (1) {
		ret = fs_test(1, test_seq, file, buff_file, buff_file_r);
		if (ret) {
			rw_test_flag = false;
			printk("fs rw thread1 test err\n");
			break;
		}
		if (++test_seq >= TEST_CNT) {
			fs_close(file);
			break;
		}
	}
	printk("quit thread1\n");
	if (rw_test_flag)
		printk("thread1: success\n");
	else
		printk("thread1: fail\n");
}

void fs_rw_thread2(void *unused1, void *unused2, void *unused3)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;
	int ret;
	bool rw_test_flag = true;

	fs_file_t_init(file);

	fs_open(file, "/SD:/test2.txt", FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	while (1) {
		ret = fs_test(2, test_seq, file, buff_file, buff_file_r);
		if (ret) {
			rw_test_flag = false;
			printk("fs rw thread2 test err\n");
			break;
		}
		if (++test_seq >= TEST_CNT) {
			fs_close(file);
			break;
		}
	}
	printk("quit thread2\n");
	if (rw_test_flag)
		printk("thread2: success\n");
	else
		printk("thread2: fail\n");
}

void fs_rw_thread3(void *unused1, void *unused2, void *unused3)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;
	int ret;
	bool rw_test_flag = true;

	fs_file_t_init(file);

	fs_open(file, "/SD:/test3.txt", FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	while (1) {
		ret = fs_test(3, test_seq, file, buff_file, buff_file_r);
		if (ret) {
			rw_test_flag = false;
			printk("fs rw thread3 test err\n");
			break;
		}
		if (++test_seq >= TEST_CNT) {
			fs_close(file);
			break;
		}
	}
	printk("quit thread3\n");
	if (rw_test_flag)
		printk("thread3: success\n");
	else
		printk("thread3: fail\n");
}

void fs_rw_thread4(void *unused1, void *unused2, void *unused3)
{
	static __attribute__((aligned(4))) u8_t buff_file[MAX_FILE_BUF]={0};
	static __attribute__((aligned(4))) u8_t buff_file_r[MAX_FILE_BUF] = {0};
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;
	static int  test_seq = 0;
	int ret;
	bool rw_test_flag = true;

	fs_file_t_init(file);

	fs_open(file, "/SD:/test4.txt", FS_O_CREATE | FS_O_WRITE | FS_O_READ);

	while (1) {
		ret = fs_test(4, test_seq, file, buff_file, buff_file_r);
		if (ret) {
			rw_test_flag = false;
			printk("fs rw thread4 test err\n");
			break;
		}		
		if (++test_seq >= TEST_CNT) {
			fs_close(file);
			break;
		}
	}
	printk("quit thread4\n");
	if (rw_test_flag)
		printk("thread4: success\n");
	else
		printk("thread4: fail\n");
}

int main(void)
{
	printk("go into the main test for fatfs-sdcard multi threads: %s\n", disk_mount_pt);

	mp.mnt_point = disk_mount_pt;
	fs_mount(&mp);

	THREAD_RW_CREATE_ALL();
	for (int i = 0; i < MAX_THREAD_RW_NUM; i++) {
		k_thread_start(&thread_id[i]);
	}

	while (1) {
		k_msleep(100);
	}
}

