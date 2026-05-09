/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

int main(void)
{
    char *data = "1234567890";
    char *mntpt = "/SD:";
    char *file_name = "/SD:/test.txt";

    printk("%s: please use shell to test storage\n", CONFIG_BOARD);
    printk("you can call [storage disk init SD] to ensure sdcard/eMMC initialized before test\n\n");
    printk("\nYou can use speed shell to test 20Mbytes read and write speed:\n \
    storage disk init SD <1 or 0(means high perf or not)>\n \
    storage disk speed\n \
    storage fatfs speed\n");
    printk("\nSet default block size, such as:\n \
    storage disk blksize <bytes>\n");
    printk("\nSpecify data pattern, such as:\n \
    storage disk datype <(0~4):DAT_0X00,DAT_0XFF,DAT_0X55AA,DAT_INC,DAT_RANDOM>\n");
    printk("\nOr set specified data to test speed, such as:\n \
    storage disk speed 32768\n \
    storage fatfs speed 32768\n");
    printk("\nSdnand shell supports read and write data:\n \
    storage disk write %s 0\n \
    storage disk read  0 1\n \
    storage fatfs write %s %s\n \
    storage fatfs read  %s\n", data, data, file_name, file_name);
    printk("\nAlso supports mkfs/mount/unmount, such as:\n \
    storage fatfs mkfs SD:\n \
    storage fatfs mount %s\n \
    storage fatfs unmount %s\n\n", mntpt, mntpt);

    return 0;
}
