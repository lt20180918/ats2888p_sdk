/*
 * Copyright (c) 2025 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>
#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include <stdlib.h>
#include <string.h>

#include "usbh_core.h"
#include "usbh_cdc_acm.h"
#include "usbh_msc.h"

#include <zephyr/logging/log.h>
#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/random/random.h>
#include <stdlib.h>
#include <string.h>

#define DISK_TEST 1

#if DT_NODE_HAS_STATUS(DT_NODELABEL(usb1), okay)
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb1))
#else
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))
#endif

extern void start_disk_test(const char *diskname, uint32_t counts);
extern void stop_disk_test(const char *diskname);

#ifdef DISK_TEST
// 挂载
void usbh_disk_run(const char *diskname)
{
    start_disk_test(diskname, 100000);
    return;
}

// 卸载
void usbh_disk_stop(const char *diskname)
{
    // stop_disk_test(diskname);
}
#endif

#ifndef DISK_TEST
static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {.type = FS_FATFS, .fs_data = &fat_fs, .mnt_point = "/USB:"};

int fs_test_main(void);
#endif

int main(void)
{
    int ret = 0;

    usbh_initialize(0, USB_REG_BASE);
    printk("Hello USBH MSC! %s\n", CONFIG_BOARD);

#ifndef DISK_TEST
    disk_access_init("USB");

    while (1) {
        while (disk_access_status("USB") != 0) {
            k_msleep(1000);
            printk("wait usbh ready\n");
        }

        if (fs_mount(&mp) != 0) {
            printk("fs mount failed");
            k_msleep(1000);
            continue;
        }

        printk("go into the main test for fatfs: %s\n", mp.mnt_point);
        ret = fs_test_main();
        fs_unmount(&mp);
    }
#endif

    return ret;
}