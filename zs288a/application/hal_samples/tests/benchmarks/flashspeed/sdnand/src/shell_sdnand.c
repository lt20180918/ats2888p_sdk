/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <types.h>
#include <zephyr/shell/shell.h>
#include <zephyr/init.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/fs/fs.h>
#include <inttypes.h>
#include <limits.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <ff.h>
#include <diskio.h>

enum shell_input_type {
	DISK_ADDR,
	FATFS_FILE,
	NAME_INVAL = -1,
};

enum gen_wdat_type {
	DAT_0X00,
	DAT_0XFF,
	DAT_0X55AA,
	DAT_INC,
	DAT_RANDOM,
	DAT_TYPE_NUM,
};

#if (defined CONFIG_SOC_FALCON)
#define MAX_RW_BUF          262144
#elif (defined CONFIG_SOC_EAGLE)
#define MAX_RW_BUF          131072
#else
#define MAX_RW_BUF          131072
#endif

#define SECTOR_SIZE         512

#define TEST_DEFUALT_DISK_NAME "NOR"  //SD、NOR
#define TEST_DEFUALT_MOUNT_PT "/NOR:" //"/SD: "/NOR:"
#define TEST_DEFAULT_FILENAME "/WRITE.TXT"

static char test_disk_name[32]=TEST_DEFUALT_DISK_NAME;
static char test_disk_mount_pt[16]=TEST_DEFUALT_MOUNT_PT;
static char file_name[32]=TEST_DEFUALT_MOUNT_PT TEST_DEFAULT_FILENAME;

static __attribute__((aligned(4))) u8_t buff_file[MAX_RW_BUF]={0};
static __attribute__((aligned(4))) u8_t buff_file_r[MAX_RW_BUF] = {0};
static FATFS fat_fs;
static uint32_t blksize_default = SECTOR_SIZE;
static uint32_t wdatype_default = DAT_RANDOM;
static u32_t test_start;
static unsigned int srand_seed = 1;
static int   high_performance = -1;

/* mounting info */
static struct fs_mount_t mp = {
	.type = FS_FATFS,
	.fs_data = &fat_fs,
};

static void srandom(unsigned int s)
{
	srand_seed = s;
}

static int random(void)
{
	#define OUTPUT_BITS (0x7fffffffU)
	#define MULTIPLIER (1103515245U)
	#define INCREMENT (12345U)

	srand_seed = (MULTIPLIER * srand_seed + INCREMENT) & OUTPUT_BITS;

	return srand_seed;
}

static void rand_get(uint8_t *output, uint32_t len)
{
	uint32_t use_len;
    int rnd;

    while (len > 0)
    {
        use_len = len;
        if (use_len > sizeof(int))
            use_len = sizeof(int);

        rnd = random();
        memcpy(output, &rnd, use_len);
        output += use_len;
        len -= use_len;
    }
}

static void gen_dat(uint8_t type, uint8_t *output, uint32_t len)
{
	switch (type) {
	case DAT_0X00:
		for (uint32_t i = 0; i < len; i++) {
			output[i] = 0x00;
		}
		break;
	case DAT_0XFF:
		for (uint32_t i = 0; i < len; i++) {
			output[i] = 0xff;
		}
		break;
	case DAT_0X55AA:
		for (uint32_t i = 0; i < len; i++) {
			if (i % 2)
				output[i] = 0x55;
			else
				output[i] = 0xaa;
		}
		break;
	case DAT_INC:
		for (uint32_t i = 0; i < len; i++) {
			output[i] = i % 256;
		}
		break;
	case DAT_RANDOM:
		srandom(k_cycle_get_32());
		rand_get(output, len);
		break;
	default:
		break;
	}
}

static void test_begin(const char *info)
{
	if (info != NULL) {
		printk("%s", info);
	}
	test_start = k_cycle_get_32();
}

static void test_end(u32_t sz)
{
	u32_t cost;
	u64_t speed;

	cost = k_cyc_to_us_floor32(k_cycle_get_32() - test_start);
	if (cost > 0) {
		speed = (u64_t)sz*1000000/1024/cost;
		printk("size(B)=%u time(us)=%u speed(KB/s)=%u\n", sz, cost, (u32_t)speed);
	}
}

static char *mntpt_prepare(char *mntpt)
{
	char *cpy_mntpt;

	cpy_mntpt = k_malloc(strlen(mntpt) + 1);
	if (cpy_mntpt) {
		strcpy(cpy_mntpt, mntpt);
	}
	return cpy_mntpt;
}

static int fs_format(uint32_t clust_sz)
{
	int res;
	static u8_t work[FF_MAX_SS] = {0};
	MKFS_PARM mkfs_opt = {
		.fmt = FM_ANY | FM_SFD,	/* Any suitable FAT */
		.n_fat = 1,		/* One FAT fs table */
		.align = 0,		/* Get sector size via diskio query */
		.n_root = CONFIG_FS_FATFS_MAX_ROOT_ENTRIES,
		.au_size = 0		/* Auto calculate cluster size */
	};

	mkfs_opt.au_size = clust_sz;

	if (!clust_sz)
		printk("\nformating fatfs, clust size=default, waiting...\n");
	else
		printk("\nformating fatfs, clust size=%dbytes, waiting...\n", clust_sz);

	res = f_mkfs(test_disk_mount_pt, &mkfs_opt, work, FF_MAX_SS);

	return res;
}

int test_fs_file_write_speed(struct fs_file_t *file, uint8_t dat_type, uint8_t *wbuf, uint32_t wbuf_size, uint32_t bytes)
{
	int ret;
	uint32_t trans_num = bytes / wbuf_size;
	int remain_bytes = bytes % wbuf_size;
	int remain_start = trans_num * wbuf_size;

	ret = fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
	if(ret < 0) {
		printk("fs open failed, ret=%d\n", ret);
		return ret;
	}

	test_begin("test fs write speed: \n");

	for(int j = 0; j < trans_num; j++){
		gen_dat(dat_type, wbuf, wbuf_size);
		ret = fs_seek(file, j*wbuf_size, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_write(file, wbuf, wbuf_size);
		if(ret < 0) {
			printk("fs write failed, ret=%d\n", ret);
			return ret;
		}
	}

	if (remain_bytes != 0) {
		gen_dat(dat_type, wbuf, remain_bytes);
		ret = fs_seek(file, remain_start, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_write(file, wbuf, remain_bytes);
		if(ret < 0) {
			printk("fs write failed, ret=%d\n", ret);
			return ret;
		}
	}

	test_end(bytes);

	ret = fs_close(file);
	if(ret < 0) {
		printk("fs close failed, ret=%d\n", ret);
		return ret;
	}

	printk("test fs %d Bytes write speed over!\n", bytes);

	return 0;
}

int test_fs_file_read_speed(struct fs_file_t *file, uint8_t *rbuf, uint32_t rbuf_size, uint32_t bytes)
{
	int ret;
	uint32_t trans_num = bytes / rbuf_size;
	int remain_bytes = bytes % rbuf_size;
	int remain_start = trans_num * rbuf_size;

	ret = fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
	if(ret < 0) {
		printk("fs open failed, ret=%d\n", ret);
		return ret;
	}

	test_begin("test fs read speed: \n");

	for(int j = 0; j < trans_num; j++) {
		ret = fs_seek(file, j*rbuf_size, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_read(file, rbuf, rbuf_size);
		if(ret < 0) {
			printk("fs read failed, ret=%d\n", ret);
			return ret;
		}
	}

	if (remain_bytes != 0) {
		ret = fs_seek(file, remain_start, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_read(file, rbuf, remain_bytes);
		if(ret < 0) {
			printk("fs read failed, ret=%d\n", ret);
			return ret;
		}
	}

	test_end(bytes);

	ret = fs_close(file);
	if(ret < 0) {
		printk("fs close failed, ret=%d\n", ret);
		return ret;
	}

	printk("test fs %d Bytes read speed over!\n", bytes);

	return 0;
}

static int test_fs_20M_write_speed(struct fs_file_t *file, u32_t sigle_file_sz)
{
	int ret;
	u32_t MAX_FILE_BUF = sigle_file_sz;
	u32_t FILE_LEN_1M  = (2048*SECTOR_SIZE/MAX_FILE_BUF);
	u32_t FILE_LEN_20M = (20*FILE_LEN_1M);

	ret = fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
	if(ret < 0) {
		printk("fs open failed, ret=%d\n", ret);
		return ret;
	}

	for(int i = 0; i < MAX_FILE_BUF; i++){
		buff_file[i] = i % 256;
	}

	test_begin("test fs 20MB write speed: \n");

	for(int j = 0; j < FILE_LEN_20M; j++){
		ret = fs_seek(file, j*MAX_FILE_BUF, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_write(file, buff_file, MAX_FILE_BUF);
		if(ret < 0) {
			printk("fs write failed, ret=%d\n", ret);
			return ret;
		}
	}

	test_end(FILE_LEN_20M*MAX_FILE_BUF);

	ret = fs_close(file);
	if(ret < 0) {
		printk("fs close failed, ret=%d\n", ret);
		return ret;
	}

	printk("test fs 20MB per %dBytesTrans write speed over!\n\n", MAX_FILE_BUF);

	return 0;
}

static int test_fs_20M_read_speed(struct fs_file_t *file, u32_t single_trans_bytes)
{
	int ret;
	u32_t MAX_FILE_BUF = single_trans_bytes;
	u32_t FILE_LEN_1M  = (2048*SECTOR_SIZE/MAX_FILE_BUF);
	u32_t FILE_LEN_20M = (20*FILE_LEN_1M);

	ret = fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
	if(ret < 0) {
		printk("fs open failed, ret=%d\n", ret);
		return ret;
	}

	memset(buff_file_r, 0, MAX_FILE_BUF);

	test_begin("test fs 20MB read speed: \n");

	for(int j = 0; j < FILE_LEN_20M; j++) {
		ret = fs_seek(file, j*MAX_FILE_BUF, FS_SEEK_SET);
		if(ret < 0) {
			printk("fs seek failed, ret=%d\n", ret);
			return ret;
		}

		ret = fs_read(file, buff_file_r, MAX_FILE_BUF);
		if(ret < 0) {
			printk("fs read failed, ret=%d\n", ret);
			return ret;
		}
	}

	test_end(FILE_LEN_20M*MAX_FILE_BUF);

	ret = fs_close(file);
	if(ret < 0) {
		printk("fs close failed, ret=%d\n", ret);
		return ret;
	}

	printk("test fs 20MB per %dBytesTrans read speed over!\n\n", MAX_FILE_BUF);

	return 0;
}

static int test_disk_write_speed(uint8_t dat_type, uint8_t *wbuf, uint32_t wbuf_size, uint32_t bytes)
{
	uint32_t trans_num = bytes / wbuf_size;
	int remain_bytes = bytes % wbuf_size;
	int remain_sectors = (remain_bytes + SECTOR_SIZE - 1) / SECTOR_SIZE;
	int remain_start = (bytes / wbuf_size) * (wbuf_size / SECTOR_SIZE);

	test_begin("test disk write speed: \n");

	for (int i = 0; i < trans_num; i++) {
		gen_dat(dat_type, wbuf, wbuf_size);
		if (disk_access_write(test_disk_name, wbuf, (i * wbuf_size) / SECTOR_SIZE, wbuf_size / SECTOR_SIZE)) {
			printk("Unable to write\n");
			return -1;
		}
	}

	if (remain_bytes != 0) {
		gen_dat(dat_type, wbuf, remain_sectors * SECTOR_SIZE);
		if (disk_access_write(test_disk_name, wbuf, remain_start, remain_sectors)) {
			printk("Unable to write\n");
			return -1;
		}
	}

	test_end(bytes);

	return 0;
}

static int test_disk_read_speed(uint8_t *rbuf, uint32_t rbuf_size, uint32_t bytes)
{
	uint32_t trans_num = bytes / rbuf_size;
	int remain_bytes = bytes % rbuf_size;
	int remain_sectors = (remain_bytes + SECTOR_SIZE - 1) / SECTOR_SIZE;
	int remain_start = (bytes / rbuf_size) * (rbuf_size / SECTOR_SIZE);

	test_begin("test disk read speed: \n");

	for (int i = 0; i < trans_num; i++) {
		if (disk_access_read(test_disk_name, rbuf, (i * rbuf_size) / SECTOR_SIZE, rbuf_size / SECTOR_SIZE)) {
			printk("Unable to read\n");
			return -1;
		}
	}

	if (remain_bytes != 0) {
		if (disk_access_read(test_disk_name, rbuf, remain_start, remain_sectors)) {
			printk("Unable to read\n");
			return -1;
		}
	}

	test_end(bytes);

	return 0;
}

static int test_disk_20M_write_speed(uint32_t bytes)
{
	u32_t sector_start_val = 0;
	u32_t MAX_FILE_BUF = bytes;
	u32_t FILE_LEN_1M  = (2048*SECTOR_SIZE/MAX_FILE_BUF);
	u32_t FILE_LEN_20M = (20*FILE_LEN_1M);

	for(int i = 0; i < MAX_FILE_BUF; i++){
		buff_file[i] = i%256;
	}

	printk("write transfer %d Bytes each time\n", bytes);
	test_begin("test disk 20MB write speed: \n");

	for(int j = 0; j < FILE_LEN_20M; j++){
		if (disk_access_write(test_disk_name, buff_file, sector_start_val, MAX_FILE_BUF/SECTOR_SIZE)) {
			printk("Unable to write\n");
			return -1;
		}
		sector_start_val += (MAX_FILE_BUF/SECTOR_SIZE);
	}

	test_end(FILE_LEN_20M*MAX_FILE_BUF);

	printk("test disk 20M per %dBytesTrans write speed over!\n\n", bytes);

	return 0;
}

static int test_disk_20M_read_speed(uint32_t bytes)
{
	u32_t sector_start_val = 0;
	u32_t MAX_FILE_BUF = bytes;
	u32_t FILE_LEN_1M  = (2048*SECTOR_SIZE/MAX_FILE_BUF);
	u32_t FILE_LEN_20M = (20*FILE_LEN_1M);

	for(int i = 0; i < MAX_FILE_BUF; i++){
		buff_file_r[i] = 0;
	}

	printk("read transfer %d Bytes each time\n", bytes);
	test_begin("test disk 20MB read speed: \n");

	for(int j = 0; j < FILE_LEN_20M; j++){
		if (disk_access_read(test_disk_name, buff_file_r, sector_start_val, MAX_FILE_BUF/SECTOR_SIZE)) {
			printk("Unable to read\n");
			return -1;
		}
		sector_start_val += (MAX_FILE_BUF/SECTOR_SIZE);
	}

	test_end(FILE_LEN_20M*MAX_FILE_BUF);

	printk("test disk 20M per %dBytesTrans read speed over!\n\n", bytes);

	return 0;
}

static int test_disk_foreach_20M_speed(void)
{
	int bytes;

	bytes = SECTOR_SIZE;

	for (int i = 0; i < 9; i++) {
		if (bytes > MAX_RW_BUF) {
			printk("disk test over due to input bytes>MAX_RW_BUF in single trans\n");
			return -2;
			break;
		}

		if (test_disk_20M_write_speed(bytes) == 0) {
			if (test_disk_20M_read_speed(bytes) != 0) {
				printk("test disk_20MB_per%dBytesTrans read speed failed\n", bytes);
				return -1;
			}
		} else {
			printk("test disk 20MB per%dBytesTrans write speed failed\n", bytes);
			return -1;
		}
		bytes *= 2;
	}

	return 0;
}

static int test_fs_foreach_20M_speed(void)
{
	uint32_t clust_sz;
	uint32_t single_trans_bytes;
	struct fs_file_t fs_file = {0};
	struct fs_file_t *file = &fs_file;

	clust_sz = SECTOR_SIZE;

	for (int i = 0; i < 8; i++) {
		fs_format(clust_sz);
		mp.mnt_point = test_disk_mount_pt;
		fs_mount(&mp);
		if (((strcmp(test_disk_name, "SD") == 0) || (strcmp(test_disk_name, "SD2") == 0))
			&& (high_performance == 1)) {
			disk_access_ioctl(test_disk_name, DISK_IOCTL_ENTER_HIGH_SPEED, NULL);
		}
		memset((u8_t *)file, 0x0, sizeof(fs_file));
		single_trans_bytes = SECTOR_SIZE;
		for (int j = 0; j < 9; j++) {
			if (test_fs_20M_write_speed(file, single_trans_bytes) == 0) {
				if (test_fs_20M_read_speed(file, single_trans_bytes) != 0) {
					printk("test fs clust_sz=%d, read %dbytes speed failed\n", clust_sz, single_trans_bytes);
					fs_unmount(&mp);
					return -1;
				}
			} else {
				printk("test fs clust_sz=%d, write %dbytes speed failed\n", clust_sz, single_trans_bytes);
				fs_unmount(&mp);
				return -1;
			}
			single_trans_bytes *= 2;
		}
		fs_unmount(&mp);
		clust_sz *= 2;
	}

	return 0;
}

static int test_disk_speed(uint32_t size)
{
	if (test_disk_write_speed(wdatype_default, buff_file, blksize_default, size) == 0) {
		if (test_disk_read_speed(buff_file_r, blksize_default, size) != 0) {
			printk("test disk %dBytes read speed failed\n", size);
			return -1;
		}
	} else {
		printk("test disk %dBytes write speed failed\n", size);
		return -1;
	}

	return 0;
}

static int test_fs_speed(uint32_t file_sz)
{
	struct fs_file_t fs_file;
	struct fs_file_t *file = &fs_file;

	fs_format(0);
	mp.mnt_point = test_disk_mount_pt;
	fs_mount(&mp);
	if (((strcmp(test_disk_name, "SD") == 0) || (strcmp(test_disk_name, "SD2") == 0))
		&& (high_performance == 1)) {
		disk_access_ioctl(test_disk_name, DISK_IOCTL_ENTER_HIGH_SPEED, NULL);
	}
	memset((u8_t *)file, 0x0, sizeof(fs_file));
	if (test_fs_file_write_speed(file, wdatype_default, buff_file, blksize_default, file_sz) == 0) {
		if (test_fs_file_read_speed(file, buff_file_r, blksize_default, file_sz) != 0) {
			printk("test fs, read %dbytes speed failed\n", file_sz);
			fs_unmount(&mp);
			return -1;
		}
	} else {
		printk("test fs, write %dbytes speed failed\n", file_sz);
		fs_unmount(&mp);
		return -1;
	}
	fs_unmount(&mp);

	return 0;
}

static int cmd_read(const struct shell *shell, size_t argc, char **argv)
{
	struct fs_file_t fs_file = {0};
	struct fs_file_t *file = &fs_file;
	char *path = NULL;
	off_t block_offset = 0x0;
	uint32_t block_num;
	bool use_fatfs = false;
	int ret;

	/* judge disk read or fatfs read */
	if (!strcmp(argv[-1], "disk")) {
		block_offset = strtol(argv[1], NULL, 0);
		if (argc > 2) {
			block_num = strtol(argv[2], NULL, 0);
		} else {
			block_num = 1;
		}
		if (block_num > MAX_RW_BUF / SECTOR_SIZE) {
			block_num = MAX_RW_BUF / SECTOR_SIZE;
		}
		use_fatfs = false;
	} else if (!strcmp(argv[-1], "fatfs")) {
		if (argv[1][0] != '/') {
			shell_error(shell, "Filename only supports abs path");
			return -ENOEXEC;
		}
		path = argv[1];
		use_fatfs = true;
	} else {
		shell_error(shell, "Unsupported storage type");
		return -ENOEXEC;
	}

	for (int i = 0; i < MAX_RW_BUF; i++) {
		buff_file_r[i] = 0;
	}

	/* read data from disk */
	if (!use_fatfs) {
		test_begin("disk read: \n");
		if (disk_access_read(test_disk_name, buff_file_r, block_offset, block_num)) {
			shell_error(shell, "Unable to read");
			return -1;
		}
		test_end(block_num*SECTOR_SIZE);
		shell_fprintf(shell, SHELL_NORMAL, "0x%08lX: ", block_offset*SECTOR_SIZE);
		for (int i = 0; i < block_num*SECTOR_SIZE; i++) {
			shell_fprintf(shell, SHELL_NORMAL, "%02X ", buff_file_r[i]);
		}
	} else {/* read data from fatfs */
		ret = fs_open(file, path, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
		if (ret < 0) {
			shell_error(shell, "fs open failed, ret=%d", ret);
			return ret;
		}
		test_begin("fs read: \n");
		ret = fs_read(file, buff_file_r, MAX_RW_BUF);
		if (ret < 0) {
			shell_error(shell, "fs read failed, ret=%d", ret);
			return ret;
		}
		test_end(ret);
		shell_fprintf(shell, SHELL_NORMAL, "filename=%s: \n", path);
		for (int i = 0; i < ret; i++) {
			shell_fprintf(shell, SHELL_NORMAL, "%02X ", buff_file_r[i]);
		}
		shell_fprintf(shell, SHELL_NORMAL, "\n");
		ret = fs_close(file);
		if (ret < 0) {
			shell_error(shell, "fs close failed, ret=%d", ret);
			return ret;
		}
	}

	return 0;
}

static int cmd_write(const struct shell *shell, size_t argc, char **argv)
{
	struct fs_file_t fs_file = {0};
	struct fs_file_t *file = &fs_file;
	char *path = NULL;
	char *data;
	uint32_t data_len;
	off_t block_offset = 0x0;
	uint32_t block_num = 1;
	bool use_fatfs = false;
	int ret;

	data     = argv[1];
	data_len = strlen(argv[1]);
	if (data_len > MAX_RW_BUF) {
		data_len = MAX_RW_BUF;
	}
	block_num = (data_len + SECTOR_SIZE - 1) / SECTOR_SIZE;

	/* judge disk read or fatfs read */
	if (!strcmp(argv[-1], "disk")) {
		block_offset = strtol(argv[2], NULL, 0);
		use_fatfs = false;
	} else if (!strcmp(argv[-1], "fatfs")) {
		if (argv[2][0] != '/') {
			shell_error(shell, "Filename only supports abs path, such as /SD:/test.txt");
			return -ENOEXEC;
		}
		path = argv[2];
		use_fatfs = true;
	} else {
		shell_error(shell, "Unsupported storage type");
		return -ENOEXEC;
	}

	for (int i = 0; i < data_len; i++) {
		buff_file[i] = data[i];
	}

	/* write data to disk */
	if (!use_fatfs) {
		test_begin("disk write: \n");
		if (disk_access_write(test_disk_name, buff_file, block_offset, block_num)) {
			shell_error(shell, "Unable to write");
			return -1;
		}
		test_end(data_len);
	} else {/* write data to fatfs */
		ret = fs_open(file, path, FS_O_CREATE | FS_O_WRITE | FS_O_READ);
		if (ret < 0) {
			shell_error(shell, "fs open failed, ret=%d", ret);
			return ret;
		}
		test_begin("fs write: \n");
		ret = fs_write(file, buff_file, data_len);
		if (ret < 0) {
			shell_error(shell, "fs write failed, ret=%d", ret);
			return ret;
		}
		test_end(data_len);
		ret = fs_close(file);
		if(ret < 0) {
			shell_error(shell, "fs close failed, ret=%d", ret);
			return ret;
		}
	}

	return 0;
}

static int cmd_speed(const struct shell *shell, size_t argc, char **argv)
{
	int data_len;
	bool test_20m  = true;
	bool use_fatfs = false;

	if (argc > 1) {
		test_20m = false;
		data_len = strtol(argv[1], NULL, 0);
		if (data_len <= 0) {
			shell_error(shell, "the bytes should be over 0");
			return -1;
		}
	}

	/* judge disk speed or fatfs speed */
	if (!strcmp(argv[-1], "disk")) {
		use_fatfs = false;
	} else if (!strcmp(argv[-1], "fatfs")) {
		use_fatfs = true;
	} else {
		shell_error(shell, "Unsupported storage type");
		return -ENOEXEC;
	}

	if ((!use_fatfs) && (!test_20m)) {
		test_disk_speed(data_len);
	} else if (use_fatfs && (!test_20m)) {
		test_fs_speed(data_len);
	} else if ((!use_fatfs) && test_20m) {
		test_disk_foreach_20M_speed();
	} else {
		test_fs_foreach_20M_speed();
	}

	return 0;
}

static int cmd_disk_blksize(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t blk_len;

	if ((strcmp(argv[-1], "disk") != 0) && ((strcmp(argv[-1], "fatfs") != 0))) {
		shell_error(shell, "Designate disk or fatfs is needed");
		return -ENOEXEC;
	}

	blk_len = strtol(argv[1], NULL, 0);
	if ((blk_len % SECTOR_SIZE) != 0) {
		shell_error(shell, "Block size should be N*%d(N=1,2,3...)", SECTOR_SIZE);
		return -1;
	}

	if (blk_len > MAX_RW_BUF) {
		shell_error(shell, "Block size should not excceed MAX_RW_BUF=%d", MAX_RW_BUF);
		return -1;
	}

	blksize_default = blk_len;
	shell_info(shell, "Set default block size = %d and it will be effective in disk/fatfs test", blksize_default);

	return 0;
}

static int cmd_datype(const struct shell *shell, size_t argc, char **argv)
{
	uint8_t datype;

	if ((strcmp(argv[-1], "disk") != 0) && ((strcmp(argv[-1], "fatfs") != 0))) {
		shell_error(shell, "Designate disk or fatfs is needed");
		return -ENOEXEC;
	}

	datype = strtol(argv[1], NULL, 0);
	if (datype > DAT_TYPE_NUM) {
		shell_error(shell, "unsupported wdatype");
	}

	wdatype_default = datype;
	shell_info(shell, "Set default wdatype = %d", wdatype_default);

	return 0;
}

static int cmd_disk_init(const struct shell *shell, size_t argc, char **argv)
{
	u64_t memory_size_mb;
	u32_t sector_count;
	u32_t sector_size;

	if (strcmp(argv[-1], "disk") != 0) {
		shell_error(shell, "Designate disk is needed");
		return -ENOEXEC;
	}

	if (argc > 1) {
		strcpy(test_disk_name, (const char *)argv[1]);
		test_disk_mount_pt[0]='/';
		strcpy(&test_disk_mount_pt[1], (const char *)argv[1]);
		strcat(test_disk_mount_pt, ":");
		strcpy(file_name, test_disk_mount_pt);
		strcat(file_name, TEST_DEFAULT_FILENAME);
		/* only SD/MMC has direct rw mode, that is high performance */
		if ((strcmp(argv[1], "SD") == 0)
			 || (strcmp(argv[1], "SD2") == 0)) {
			if ((strcmp(argv[2], "1") == 0)) {
				high_performance = 1;
			} else {
				high_performance = 0;
			}
		}
	}
	shell_info(shell, "test_disk_name:%s", test_disk_name);
	shell_info(shell, "test_disk_mount_pt:%s", test_disk_mount_pt);
	shell_info(shell, "file_name:%s", file_name);

	if (disk_access_init(test_disk_name) != 0) {
		shell_error(shell, "%s storage init ERROR!", test_disk_name);
		return -1;
	}

	if (disk_access_ioctl(test_disk_name, DISK_IOCTL_GET_SECTOR_COUNT, &sector_count)) {
		shell_error(shell, "Unable to get sector count");
		return -1;
	}
	shell_info(shell, "Block count %u", sector_count);

	if (disk_access_ioctl(test_disk_name, DISK_IOCTL_GET_SECTOR_SIZE, &sector_size)) {
		shell_error(shell, "Unable to get sector size");
		return -1;
	}
	shell_info(shell, "Sector size %u", sector_size);

	memory_size_mb = (u64_t)sector_count * sector_size;
	shell_info(shell, "Memory Size(MB) %u", (u32_t)(memory_size_mb>>20));

	if (high_performance == 1)
		disk_access_ioctl(test_disk_name, DISK_IOCTL_ENTER_HIGH_SPEED, NULL);
	else if (high_performance == 0)
		disk_access_ioctl(test_disk_name, DISK_IOCTL_EXIT_HIGH_SPEED, NULL);

	return 0;
}

static int cmd_fatfs_mkfs(const struct shell *shell, size_t argc, char **argv)
{
	int ret;
	static u8_t work[FF_MAX_SS] = {0};
	const char *mkfs_pt;
	MKFS_PARM mkfs_opt = {
		.fmt = FM_ANY | FM_SFD,	/* Any suitable FAT */
		.n_fat = 1,		/* One FAT fs table */
		.align = 0,		/* Get sector size via diskio query */
		.n_root = CONFIG_FS_FATFS_MAX_ROOT_ENTRIES,
		.au_size = 0		/* Auto calculate cluster size */
	};

	if (strcmp(argv[-1], "fatfs") != 0) {
		shell_error(shell, "Mkfs should designate filesystem such as fatfs");
		return -ENOEXEC;
	}

	if (argc > 1) {
		mkfs_pt = (const char *)argv[1];
	} else {
		mkfs_pt = test_disk_mount_pt;
	}

	ret = f_mkfs(mkfs_pt, &mkfs_opt, work, FF_MAX_SS);
	if (ret == 0) {
		shell_info(shell, "disk %s made into fatfs success", mkfs_pt);
	}

	return ret;
}

static int cmd_fatfs_mount(const struct shell *shell, size_t argc, char **argv)
{
	int ret;
	const char *mount_pt;

	if (strcmp(argv[-1], "fatfs") != 0) {
		shell_error(shell, "Mount should designate filesystem such as fatfs");
		return -ENOEXEC;
	}

	if (argc > 1) {
		/* k_malloc mount_pt */
		mount_pt = mntpt_prepare(argv[1]);
	} else {
		mount_pt = test_disk_mount_pt;
	}

	if (!mount_pt) {
		shell_error(shell, "Failed to allocate buffer for mount point");
		return -ENOEXEC;
	}

	mp.mnt_point = mount_pt;
	ret = fs_mount(&mp);
	if (ret == 0) {
		shell_info(shell, "Mount %s success", mount_pt);
		if (((strcmp(test_disk_name, "SD") == 0) || (strcmp(test_disk_name, "SD2") == 0))
			&& (high_performance == 1)) {
			disk_access_ioctl(test_disk_name, DISK_IOCTL_ENTER_HIGH_SPEED, NULL);
		}
	} else {
		/* k_free is coresponding to k_malloc if mount fail */
		if (argc > 1)
			k_free((char *)mount_pt);
		mp.mnt_point = NULL;
	}

	return ret;
}

static int cmd_fatfs_unmount(const struct shell *shell, size_t argc, char **argv)
{
	int ret;
	const char *unmount_pt;

	if (strcmp(argv[-1], "fatfs") != 0) {
		shell_error(shell, "Unmount should designate filesystem such as fatfs");
		return -ENOEXEC;
	}

	if (argc > 1) {
		unmount_pt = (const char *)argv[1];
	} else {
		unmount_pt = test_disk_mount_pt;
	}

	if (strcmp(mp.mnt_point, unmount_pt) != 0) {
		shell_error(shell, "unmount %s is necessary", mp.mnt_point);
	}

	mp.mnt_point = unmount_pt;
	ret = fs_unmount(&mp);
	if (ret == 0) {
		shell_info(shell, "Unmount %s success", unmount_pt);
	}

	return ret;
}

/* storage type: disk/fatfs */
SHELL_STATIC_SUBCMD_SET_CREATE(sub_interface,
	SHELL_CMD_ARG(read, NULL, "Read data, syntax:- storage <disk or fatfs> read <block_offset or filename> [<blocks>]", cmd_read, 2, 1),
	SHELL_CMD_ARG(write, NULL, "Write data, syntax:- storage <disk or fatfs> write <data> <block_offset or filename>", cmd_write, 3, 0),
	SHELL_CMD_ARG(speed, NULL, "speed test, syntax:- storage <disk or fatfs> speed [<bytes>]", cmd_speed, 1, 1),
	SHELL_CMD_ARG(blksize, NULL, "Set default block size, syntax:- storage disk blksize <bytes>", cmd_disk_blksize, 2, 0),
	SHELL_CMD_ARG(datype, NULL, "Set default wdata pattern, syntax:- storage disk datype <(0~4):DAT_0X00,DAT_0XFF,DAT_0X55AA,DAT_INC,DAT_RANDOM>", cmd_datype, 2, 0),
	SHELL_CMD_ARG(init, NULL, "disk init, syntax:- storage disk init [<disk name>](NOR in default) [<high performance(1) or not>]", cmd_disk_init, 1, 2),
	SHELL_CMD_ARG(mkfs, NULL, "fatfs mkfs, syntax:- storage fatfs mkfs [<disk>](NOR: in default)", cmd_fatfs_mkfs, 1, 1),
	SHELL_CMD_ARG(mount, NULL, "fatfs mount, syntax:- storage fatfs mount [<abs path>](/NOR: in default)", cmd_fatfs_mount, 1, 1),
	SHELL_CMD_ARG(unmount, NULL, "fatfs unmount, syntax:- storage fatfs unmount [<abs path>](/NOR: in default)", cmd_fatfs_unmount, 1, 1),
	SHELL_SUBCMD_SET_END
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_storage,
	SHELL_CMD(fatfs, &sub_interface, "[fatfs]", NULL),
	SHELL_CMD(disk, &sub_interface, "[disk]", NULL),
	SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(storage, &sub_storage, "Sdnand commands", NULL);
