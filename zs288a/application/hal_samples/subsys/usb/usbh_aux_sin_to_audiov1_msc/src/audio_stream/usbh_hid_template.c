/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_core.h"
#include "usbh_hid.h"

static uint8_t hid_buffer[CONFIG_USBHOST_REQUEST_BUFFER_LEN];


volatile bool hid_running;
usb_osal_thread_t hid_thread_handle;

static void process_hid_data(uint8_t *data, uint32_t len)
{
    if (len > 0) {
        for (uint32_t i = 0; i < len; i++) {
            USB_LOG_RAW("Byte %u: 0x%02X\r\n", i, data[i]);
        }
    }
}

void usbh_hid_callback(void *arg, int nbytes)
{
    if (!hid_running) {
        return;
    }

    if (nbytes >= 0) {
        process_hid_data(hid_buffer, nbytes);
    } else {
        USB_LOG_ERR("Transfer error: %d\r\n", nbytes);
        hid_running = false;
    }
}

static void usbh_hid_thread(void *argument)
{
    struct usbh_hid *hid_class = (struct usbh_hid *)argument;
    int ret;

    usbh_int_urb_fill(
        &hid_class->intin_urb,
        hid_class->hport,
        hid_class->intin,
        hid_buffer,
        hid_class->intin->wMaxPacketSize,
        0,
        usbh_hid_callback,
        hid_class
    );

    while (hid_running) {
        usb_osal_msleep(1);
        ret = usbh_submit_urb(&hid_class->intin_urb);
    }

    USB_LOG_DBG("HID thread exiting...\r\n");
    hid_thread_handle = NULL;
    usb_osal_thread_delete(NULL);
}

void usbh_hid_run(struct usbh_hid *hid_class)
{
    if (hid_running) {
        USB_LOG_WRN("HID thread is already running\r\n");
    }

    hid_running = true;

    hid_thread_handle = usb_osal_thread_create(
        "hid_thread",
        2048,
        CONFIG_USBHOST_PSC_PRIO + 1,
        usbh_hid_thread,
        hid_class
    );

    if (hid_thread_handle == NULL) {
        USB_LOG_ERR("Failed to create HID thread\r\n");
        hid_running = false;
    }
}


void usbh_hid_stop(struct usbh_hid *hid_class)
{
    if (!hid_running) {
        USB_LOG_WRN("HID thread is not running\r\n");
    }

    hid_running = false;

    hid_thread_handle = NULL;
}

