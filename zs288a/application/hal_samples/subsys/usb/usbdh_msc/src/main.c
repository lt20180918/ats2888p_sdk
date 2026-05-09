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

#include "usbd_msc_hal.h"
#include "usbh_msc_hal.h"

#ifdef CONFIG_USB_HAL
#include <drivers/usb/usb_hal.h>
#else
#include <drivers/usb/usb_hotplug.h>
#include "_hotplug_manager.h"
#endif

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_main, LOG_LEVEL_INF);

#define USB0_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#ifdef CONFIG_USB_HAL
void usb_hotplug_callback(struct usb_info *usb, uint8_t mode, uint8_t conn_state)
{
    printk("usb_hotplug_callback mode:%d connect:%d\n", mode, conn_state);
}

int main(void)
{
#ifdef CONFIG_CHERRYUSB_DEVICE
    usbd_msc_dev_init(0, USB0_REG_BASE);
#endif
#ifdef CONFIG_CHERRYUSB_HOST
    usbh_initialize(0, USB0_REG_BASE);
#endif
    usb_hotplug_callback_register(usb_info_get(0, USB_ROLE_DEVICE), usb_hotplug_callback);
    while(1){
        k_sleep(K_MSEC(1000));
    }
    return 0;
}
#else

uint8_t dev_type = 0;
uint8_t dev_state = 0;

int main(void)
{
    int ret = 0;

    printk("Hello World! %s\n", CONFIG_BOARD);
    _hotplug_manager_init();

    while (1) {
        if (dev_type == 3) {
            if (dev_state == 1) {
                printk("device in\n");
                usbd_msc_dev_init(0, USB0_REG_BASE);
                usbd_hotplug_init(0);
            } else {
                printk("device out\n");
                usbd_msc_dev_deinit();
                usbd_hotplug_deinit(0);
            }
        } else if (dev_type == 4) {
#ifdef CONFIG_CHERRYUSB_HOST
            if (dev_state == 1) {
                printk("host in\n");
                ret = fs_test_main();
            } else {
                printk("host out\n");
                usbh_fs_unmount();
            }
#endif
        }
        dev_type = 0;
        dev_state = 0;
        k_sleep(K_MSEC(1));
    }

    return 0;
}
#endif
