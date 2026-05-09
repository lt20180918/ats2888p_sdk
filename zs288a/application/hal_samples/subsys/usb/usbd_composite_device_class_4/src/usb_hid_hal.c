/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>

#include "usb_composite_dev_desc.h"
#include "usb_hid_hal.h"
#include "usbd_hid.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_hid_hal, LOG_LEVEL);

struct usbd_interface hid_intf;
static struct k_sem hid_write_sem;

__attribute__((aligned(4))) u8_t data[HID_SIZE_CONSUMER];

static int usb_hid_tx(u8_t *buf, u16_t len, u8_t cmd)
{
    /* wait one interval at most, unit: 125us */
    k_sem_take(&hid_write_sem, K_MSEC(1000));

    buf[0] = REPORT_ID_6;
    buf[1] = cmd;

    return usbd_ep_start_write(0, HID_INT_EP, buf, len);
}

static int usb_hid_tx_command(uint8_t hid_cmd)
{
    int ret;

    ret = usb_hid_tx(data, HID_SIZE_CONSUMER, hid_cmd);
    if (ret >= 0) {
        usb_hid_tx(data, HID_SIZE_CONSUMER, 0);
    }

    return ret;
}

int usb_hid_pause_play(void)
{
    return usb_hid_tx_command(PLAYING_AND_PAUSE);
}

int usb_hid_volume_down(void)
{
    return usb_hid_tx_command(PLAYING_VOLUME_DEC);
}

int usb_hid_volume_up(void)
{
    return usb_hid_tx_command(PLAYING_VOLUME_INC);
}

int usb_hid_play_next(void)
{
    return usb_hid_tx_command(PLAYING_NEXTSONG);
}

int usb_hid_play_prev(void)
{
    return usb_hid_tx_command(PLAYING_PREVSONG);
}

static void usbd_hid_int_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    k_sem_give(&hid_write_sem);
}

/*!< hid endpoint call back */
static struct usbd_endpoint hid_in_ep = {.ep_cb = usbd_hid_int_callback, .ep_addr = HID_INT_EP};

void usb_hid_dev_init(uint8_t busid)
{
    usbd_add_interface(
        busid, usbd_hid_init_intf(busid, &hid_intf, hid_dev_report_desc, HID_DEV_REPORT_DESC_SIZE));
    usbd_add_endpoint(busid, &hid_in_ep);
    k_sem_init(&hid_write_sem, 1, 1);
}
