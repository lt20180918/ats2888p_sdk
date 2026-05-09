/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include "uacv1_hid_report_desc.h"
#include "uacv1_device_desc.h"
#include "usbd_hid.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_hid, LOG_LEVEL);

struct usbd_interface hid_intf;
static struct k_sem hid_write_sem;
static uint32_t write_ret_bytes;
#ifdef CONFIG_USB_HID_VENDOR_REPORT
static struct k_sem hid_read_sem;
static uint32_t read_ret_bytes;
#endif

__attribute__((aligned(4))) u8_t data[HID_AUDIO_SIZE_CONSUMER];

static int usb_hid_tx(u8_t *buf, u16_t len, u8_t cmd)
{
    /* wait one interval at most, unit: 125us */
    k_sem_take(&hid_write_sem, K_MSEC(1000));

    buf[0] = HID_AUDIO_REPORT_ID;
    buf[1] = cmd;

    return usbd_ep_start_write(0, HID_INT_EP, buf, len);
}

static int usb_hid_tx_command(uint8_t hid_cmd)
{
    int ret;

    ret = usb_hid_tx(data, HID_AUDIO_SIZE_CONSUMER, hid_cmd);
    if (ret >= 0) {
        usb_hid_tx(data, HID_AUDIO_SIZE_CONSUMER, 0);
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
    write_ret_bytes = nbytes;
    k_sem_give(&hid_write_sem);
}

#ifdef CONFIG_USB_HID_VENDOR_REPORT
usbd_hid_vendor_read_handler usbd_hid_vendor_read_callback = NULL;

void usbd_hid_vendor_read_callback_register(usbd_hid_vendor_read_handler cb)
{
    usbd_hid_vendor_read_callback = cb;
}

static void usbd_hid_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    read_ret_bytes = nbytes;
    k_sem_give(&hid_read_sem);
    if (usbd_hid_vendor_read_callback == NULL) {
        return;
    }
    usbd_hid_vendor_read_callback();
}

int usbd_hid_vendor_write(uint8_t *write_buffer, uint32_t write_len,  uint32_t *ret_bytes, int32_t timeout)
{
    int ret;

	ret = usbd_ep_start_write(0, HID_INT_EP, write_buffer, write_len);

	if (ret < 0) {
		return ret;
	}

	if (k_sem_take(&hid_write_sem,  K_MSEC(timeout)) != 0) {
		return -ETIME;
	}

	*ret_bytes = write_ret_bytes;

    return 0;
}

int usbd_hid_vendor_read(uint8_t *read_buffer, uint32_t read_len, uint32_t *ret_bytes, int32_t timeout)
{
	int ret;

	ret = usbd_ep_start_read(0, HID_OUT_EP, read_buffer, read_len);

	if (ret < 0) {
		return ret;
	}

	if (timeout == -1) {
		ret = k_sem_take(&hid_read_sem, K_FOREVER);
	} else if (timeout != 0) {
		ret = k_sem_take(&hid_read_sem, K_MSEC(timeout));
	}

	if (ret != 0) {
		return -ETIME;
	}

	*ret_bytes = read_ret_bytes;

    return 0;
}
#endif

/*!< hid endpoint call back */
static struct usbd_endpoint hid_in_ep = {.ep_cb = usbd_hid_int_callback, .ep_addr = HID_INT_EP};
#ifdef CONFIG_USB_HID_VENDOR_REPORT
static struct usbd_endpoint hid_out_ep = {.ep_cb = usbd_hid_out_callback, .ep_addr = HID_OUT_EP};
#endif

void usb_hid_dev_init(uint8_t busid)
{
    usbd_add_interface(
        busid, usbd_hid_init_intf(busid, &hid_intf, hid_dev_report_desc, HID_DEV_REPORT_DESC_SIZE));
    usbd_add_endpoint(busid, &hid_in_ep);
#ifdef CONFIG_USB_HID_VENDOR_REPORT
    usbd_add_endpoint(busid, &hid_out_ep);
    k_sem_init(&hid_read_sem, 1, 1);
#endif

    k_sem_init(&hid_write_sem, 1, 1);
}
