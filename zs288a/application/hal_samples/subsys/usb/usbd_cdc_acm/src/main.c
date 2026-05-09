/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include "usbd_core.h"
#include "usbd_cdc_acm.h"
#include "usbd_cdc_acm_hal.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usbd_cdc_acm_main, LOG_LEVEL_INF);

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[2048];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[2048];

int ret;
u32_t ret_bytes;

int main(void)
{
    printk("cdc_acm_test: %s\n", CONFIG_BOARD);
    cdc_acm_init(0);
    while (1) {
        k_sleep(K_MSEC(50));
        if (usb_cdc_dev_configured()) {
            ret = usbd_cdc_ep_read(read_buffer, 2048, &ret_bytes, -1);
            printk("ret_bytes:%d\n", ret_bytes);

            if (ret == 0) {
                for (int i = 0; i < ret_bytes; i++) {
                    printk("%02x ", read_buffer[i]);
                }
                printk("\n");
            }
        }
    }

    return 0;
}

static int shell_cdc_acm_test(const struct shell *shell, size_t argc, char **argv)
{
    u32_t i, write_bytes;
    if (!usb_cdc_dev_configured()) {
        LOG_ERR("usb cdc acm not ready!");
        return -1;
    }

    if (!strcmp(argv[1], "1")) {
        for (i = 0; i < 6; i++) {
            write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(write_buffer, 6, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "2")) {
        for (i = 0; i < 64; i++) {
            write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(write_buffer, 64, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "3")) {
        for (i = 0; i < 76; i++) {
            write_buffer[i] = i + 'a' - 1;
        }
        usbd_cdc_ep_write(write_buffer, 76, &write_bytes, 1000);
    } else if (!strcmp(argv[1], "4")) {
        for (i = 0; i < 2048; i++) {
            write_buffer[i] = 'b';
        }
        usbd_cdc_ep_write(write_buffer, 2048, &write_bytes, 1000);
    }
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_cdc_acm_main,
                               SHELL_CMD(tx, NULL, "cdc tx: tx [1/2/3/4]", shell_cdc_acm_test), );

SHELL_CMD_REGISTER(cdc, &usb_cdc_acm_main, "cdc cmd", NULL);
