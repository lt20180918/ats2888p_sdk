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

#include "usbh_msc.h"
#include <zephyr/storage/disk_access.h>
#include <ff.h>

#if DT_NODE_HAS_STATUS(DT_NODELABEL(usb1), okay)
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb1))
#else
#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))
#endif

bool usb0_running_flag = false;
bool usb1_running_flag = false;
bool usb0_enable_flag = false;
bool usb1_enable_flag = false;

usb_osal_sem_t usb_sumbit_sem;

static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {.type = FS_FATFS, .fs_data = &fat_fs, .mnt_point = "/USB:"};

usb_osal_thread_t usbh_audio_thread_handle;
usb_osal_thread_t usbh_msc_thread_handle;
usb_osal_thread_t usbh_mode_thread_handle;

int fs_test_main(void);

extern int aux_adc_stop(void);

static void usbh_audio_thread(void *argument)
{
    while(1) {
        usb_osal_sem_take(usb_sumbit_sem, USB_OSAL_WAITING_FOREVER);
        usbh_audio_speaker_trigger(&speaker);
        if (!usb1_running_flag) {
            break;
        }
    }
    printk("usbh audio thread exiting...\r\n");
    usbh_audio_thread_handle = NULL;
    usb_osal_thread_delete(NULL);
}

static void usbh_msc_thread(void *argument)
{
    while(disk_access_status("USB") !=0) {
        k_msleep(1000);
        if (!usb0_running_flag) {
            break;
        }
        printk("wait usbh msc ready\n");
    }

    fs_mount(&mp);

    while(1) {
        if (!usb0_running_flag) {
            break;
        }
        fs_test_main();
        fs_unmount(&mp);
    }

    printk("usbh msc thread exiting...\r\n");
    usbh_msc_thread_handle = NULL;
    usb_osal_thread_delete(NULL);
}

static void usbh_mode_thread(void *argument)
{
    while(1) {
        if (usb0_enable_flag) {
            if (usb1_running_flag) {
                usb1_running_flag = false;
                aux_adc_stop();
                usbh_deinitialize(1);
            }
            usbh_initialize(0, DT_REG_ADDR(DT_NODELABEL(usb)));
            usb0_enable_flag = false;
            usb0_running_flag = true;
            usbh_msc_thread_handle = usb_osal_thread_create(
                "usbh_msc_thread",
                2048,
                CONFIG_USBHOST_PSC_PRIO,
                usbh_msc_thread,
                NULL
            );

        } else if (usb1_enable_flag) {
            if (usb0_running_flag) {
                usb0_running_flag = false;
                printk("usb_deinitialize0\n");
                usbh_deinitialize(0);
            }
            usbh_initialize(1, DT_REG_ADDR(DT_NODELABEL(usb1)));
            usb1_enable_flag = false;
            usb1_running_flag = true;
            usbh_audio_thread_handle = usb_osal_thread_create(
                "usbh_audio_thread",
                2048,
                CONFIG_USBHOST_PSC_PRIO,
                usbh_audio_thread,
                NULL
            );
        }
        k_msleep(10);
    }
}

int main(void)
{
    printk("Hello World! %s\n", CONFIG_BOARD);

    usb_sumbit_sem = usb_osal_sem_create(0);
    disk_access_init("USB");

    if (usb_sumbit_sem == NULL)
    {
        while (1) {
            USB_LOG_ERR("Semaphore creation failed.\n");
            k_msleep(1000);
        }
    }

    usbh_mode_thread_handle = usb_osal_thread_create(
        "usbh_mode_thread",
        2048,
        CONFIG_USBHOST_PSC_PRIO + 1,
        usbh_mode_thread,
        NULL
    );
    while (1) {
        k_msleep(1000);
    }

    return 0;
}

static int shell_usb_host_test_trl(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "usb0")) {
        usb0_enable_flag = true;
    } else if (!strcmp(argv[1], "usb1")) {
        usb1_enable_flag = true;
    }
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_host_test,
                               SHELL_CMD(host, NULL, "hid media key control",
                                         shell_usb_host_test_trl), );

SHELL_CMD_REGISTER(usb, &usb_host_test, "hid media key ctrl", NULL);


