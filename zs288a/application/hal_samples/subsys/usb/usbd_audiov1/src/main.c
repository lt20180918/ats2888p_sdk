/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include "usbd_core.h"
#include "usbh_core.h"
#include "uacv1_hal.h"
#include "uacv1_hid_report_desc.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_main, LOG_LEVEL_INF);

uint8_t hid_test_flag = 0;
uint8_t dev_type = 0;
uint8_t dev_state = 0;

int main(void)
{
    printk("Hello World! %s\n", CONFIG_BOARD);

    uac_hal_init(NULL);

    int i, ret;
    while (1) {
        if (dev_type == 3) {
            if (dev_state == 1) {
                printk("device in\n");
                uac_hal_init(NULL);
            } else {
                printk("device out\n");
                uac_hal_deinit();
            }
        } else if (dev_type == 4) {
#ifdef CONFIG_CHERRYUSB_HOST
            if (dev_state == 1) {
                printk("host in\n");
            } else {
                printk("host out\n");
            }
#endif
        }

        dev_type = 0;
        dev_state = 0;
        k_sleep(K_MSEC(500));

    repeat:
        if (hid_test_flag == 1) {
            for (i = 0; i < 50; i++) {
                ret = usb_hid_volume_down();
                if (ret < 0) {
                    hid_test_flag = 0;
                    goto repeat;
                }
                k_sleep(K_MSEC(10));
            }

            k_sleep(K_MSEC(1000));
            for (i = 0; i < 50; i++) {
                ret = usb_hid_volume_up();
                if (ret < 0) {
                    hid_test_flag = 0;
                    goto repeat;
                }
                k_sleep(K_MSEC(10));
            }
        }
    }

    return 0;
}

#ifdef CONFIG_USB_HID_VENDOR_REPORT
__attribute__((aligned(4))) uint8_t hid_vendor_data[64];
static uint32_t ret_bytes;
#endif

void usbd_hid_vendor_callback(void)
{
    for (uint8_t i = 0; i < 64; i++) {
        printk(" %d\n", hid_vendor_data[i]);
    }
    usbd_hid_vendor_read(hid_vendor_data, 64, &ret_bytes, 0);
}

static int shell_hid_media_key_trl(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "down")) {
        usb_hid_volume_down();
    } else if (!strcmp(argv[1], "up")) {
        usb_hid_volume_up();
    } else if (!strcmp(argv[1], "next")) {
        usb_hid_play_next();
    } else if (!strcmp(argv[1], "pre")) {
        usb_hid_play_prev();
    } else if (!strcmp(argv[1], "pause")) {
        usb_hid_pause_play();
    } else if (!strcmp(argv[1], "start")) {
        hid_test_flag = 1;
    } else if (!strcmp(argv[1], "stop")) {
        hid_test_flag = 0;
    }
#ifdef CONFIG_USB_HID_VENDOR_REPORT
    else if (!strcmp(argv[1], "vendor")) {
        if (!strcmp(argv[2], "write")) {
            memset(hid_vendor_data, 0xFF, 64);
            hid_vendor_data[0] = HID_VENDOR_REPORT_ID;
            usbd_hid_vendor_write(hid_vendor_data, 64, &ret_bytes, 1000);
        } else if (!strcmp(argv[2], "read")) {
            usbd_hid_vendor_read_callback_register(usbd_hid_vendor_callback);
            usbd_hid_vendor_read(hid_vendor_data, 64, &ret_bytes, 0);
        }
    }
#endif

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_hid_media,
                               SHELL_CMD(hid, NULL, "hid media key control",
                                         shell_hid_media_key_trl), );

SHELL_CMD_REGISTER(key, &usb_hid_media, "hid media key ctrl", NULL);
