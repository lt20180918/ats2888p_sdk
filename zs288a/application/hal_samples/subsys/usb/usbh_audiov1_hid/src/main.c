/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/fs/fs.h>
#include <zephyr/sys/ring_buffer.h>
#include "usbh_core.h"

#if DT_NODE_HAS_STATUS(DT_NODELABEL(usb1), okay)
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb1))
#else
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))
#endif

int main(void)
{
    usbh_initialize(0, USB_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);

    while (1) {
        k_msleep(1000);
    }

    return 0;
}