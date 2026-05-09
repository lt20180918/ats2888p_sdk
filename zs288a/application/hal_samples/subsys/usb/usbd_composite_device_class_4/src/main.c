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

#include "usb_composite_dev_hal.h"

#ifdef CONFIG_USB_HAL
#include <drivers/usb/usb_hal.h>
#else
#include <drivers/usb/usb_hotplug.h>
#include "_hotplug_manager.h"
#endif

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_main, LOG_LEVEL_INF);

uint8_t hid_test_flag = 0;
uint8_t dev_in_flag = 0;

#ifdef CONFIG_USB_HAL
void usb_hotplug_callback(struct usb_info *usb, uint8_t mode, uint8_t conn_state)
{
    printk("usb_hotplug_callback mode:%d connect:%d\n", mode, conn_state);
    if (mode == USB_MODE_DEVICE) {
        dev_in_flag = conn_state;
    }
}
#else
uint8_t dev_type = 0;
uint8_t dev_state = 0;
#endif

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t cdc_read_buffer[2048];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t cdc_write_buffer[2048];

int main(void)
{
    int i, ret;
    u32_t ret_bytes;

    printk("Hello World! %s\n", CONFIG_BOARD);

#ifdef CONFIG_USB_HAL
#ifdef CONFIG_CHERRYUSB_DEVICE
    uac_hal_init(NULL);
#endif
    usb_hotplug_callback_register(usb_info_get(0, USB_ROLE_DEVICE), usb_hotplug_callback);
#else
    _hotplug_manager_init();
#endif

    while (1) {

#ifndef CONFIG_USB_HAL
        if (dev_type == 3) {
            if (dev_state == 1) {
                printk("device in\n");
                uac_hal_init(NULL);
                usbd_hotplug_init(0);
                dev_in_flag = 1;
            } else {
                printk("device out\n");
                uac_hal_deinit();
                usbd_hotplug_deinit(0);
                dev_in_flag = 0;
            }
        } else if (dev_type == 4) {
#ifdef CONFIG_CHERRYUSB_HOST
            if (dev_state == 1) {
                printk("host in\n");
                // usbh_hotplug_init(0);
            } else {
                printk("host out\n");
                // usbh_hotplug_deinit(0);
            }
#endif
        }

        dev_type = 0;
        dev_state = 0;
#endif
        k_sleep(K_MSEC(1));
        if (dev_in_flag && usb_dev_status_configured()) {
            ret = usbd_cdc_ep_read(cdc_read_buffer, 2048, &ret_bytes, -1);
            printk("ret_bytes:%d\n", ret_bytes);

            if (ret == 0) {
                for (i = 0; i < ret_bytes; i++) {
                    printk("%02x ", cdc_read_buffer[i]);
                }
                printk("\n");
            }
        }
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

static int usb_composite_device_test_cmd(const struct shell *shell, size_t argc, char **argv)
{
    u32_t i, write_bytes;
    if (!usb_dev_status_configured()) {
        LOG_ERR("usb device not ready!");
        return -1;
    }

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
    } else if (!strcmp(argv[1], "1")) {
        for (i = 0; i < 6; i++) {
            cdc_write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(cdc_write_buffer, 6, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "2")) {
        for (i = 0; i < 64; i++) {
            cdc_write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(cdc_write_buffer, 64, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "3")) {
        for (i = 0; i < 76; i++) {
            cdc_write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(cdc_write_buffer, 76, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "4")) {
        for (i = 0; i < 2048; i++) {
            cdc_write_buffer[i] = 'b';
        }
        usbd_cdc_ep_write(cdc_write_buffer, 2048, &write_bytes, 1000);
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_com_dev_cmd,
                               SHELL_CMD(cmd, NULL, "usb composite device test command",
                                         usb_composite_device_test_cmd), );

SHELL_CMD_REGISTER(key, &usb_com_dev_cmd, "usb composite device test command", NULL);
