/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>
#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include <stdlib.h>
#include <string.h>
#include "usbh_msc_hal.h"

#define MAX_FILE_BUF 512
#define FILE_LEN_1M  2048

static const char *disk_mount_pt = "/USB:";
// static FILE file;
static char *file_name = "/USB:/WRITE_H.TXT";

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
            printk("[FILE] %s (size = %zu)\n", entry.name, entry.size);
        }
    }

    /* Verify fs_closedir() */
    fs_closedir(&dirpoint);

    return res;
}

static int fs_test(void)
{
    static u8_t buff_file[MAX_FILE_BUF] = {0};
    static u8_t buff_file_r[MAX_FILE_BUF] = {0};
    struct fs_file_t fs_file;
    struct fs_file_t *file = &fs_file;
    static int test_seq = 0;
    int ret = 0;

    fs_file_t_init(file);

    fs_open(file, file_name, FS_O_CREATE | FS_O_WRITE | FS_O_READ);

    for (int j = 0; j < FILE_LEN_1M; j++) {
        for (int i = 0; i < MAX_FILE_BUF; i++) {
            buff_file[i] = i % 256;
        }

        fs_seek(file, j * MAX_FILE_BUF, FS_SEEK_SET);
        if (ret != 0) {
            goto error_exit;
        }

        fs_write(file, buff_file, MAX_FILE_BUF);
        if (ret != 0) {
            goto error_exit;
        }

        // fs_close(file);

        memset(buff_file_r, 0, MAX_FILE_BUF);

        // fs_open(file, file_name, FS_O_READ);

        fs_seek(file, j * MAX_FILE_BUF, FS_SEEK_SET);
        if (ret != 0) {
            goto error_exit;
        }

        fs_read(file, buff_file_r, MAX_FILE_BUF);
        if (ret != 0) {
            goto error_exit;
        }

        if (memcmp(buff_file, buff_file_r, MAX_FILE_BUF)) {
            fs_close(file);
            printk("write and read are not the same. diff: %d, seq: %d\n", j, test_seq);
            return -1;
        }
    }

    fs_close(file);

    printk("fs write and read test ok, seq=%d\n", test_seq++);

    return 0;

error_exit:

    fs_close(file);

    return -1;
}

#define TEST_NUM 20

int fs_test_main(void)
{
    int ret = 0;

    while (1) {
        lsdir(disk_mount_pt);

        do {
            ret = fs_test();
            if (ret < 0) {
                printk("fstest err\n");
                return -1;
            }
            k_msleep(1000);
        } while (1); // (access_cnt < TEST_NUM);
    }

    return ret;
}
