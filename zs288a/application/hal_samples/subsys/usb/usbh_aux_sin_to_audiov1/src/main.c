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
#include "uac_template.h"

#if DT_NODE_HAS_STATUS(DT_NODELABEL(usb1), okay)
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb1))
#else
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))
#endif

usb_osal_sem_t usb_sumbit_sem;

int main(void)
{
    printk("Hello World! %s\n", CONFIG_BOARD);

    usbh_initialize(0, USB_REG_BASE);

    usb_sumbit_sem = usb_osal_sem_create(0);

    if (usb_sumbit_sem == NULL)
    {
        while (1) {
            USB_LOG_ERR("Semaphore creation failed.\n");
            k_msleep(1000);
        }
    }

    while (1) {
        usb_osal_sem_take(usb_sumbit_sem, USB_OSAL_WAITING_FOREVER);
        usbh_audio_speaker_trigger(&speaker);
    }

    return 0;
}

