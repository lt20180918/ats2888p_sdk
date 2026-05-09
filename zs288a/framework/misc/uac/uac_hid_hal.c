/*
 * Copyright (c) 2018 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <usb/class/usb_audio.h>
#include <usb/usb_device.h>
#include <zephyr/shell/shell.h>

#include "uac_hid_report_desc.h"

#define LOG_LEVEL LOG_LEVEL_DBG
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usb_hid_hal);

static system_call_status_flag call_status_cb;
static u32_t g_recv_report;
static u8_t usb_hid_out_buf[CONFIG_HID_MAX_PAYLOAD_SIZE] __aligned(4);

static struct k_sem hid_write_sem;

void usb_audio_register_call_status_cb(system_call_status_flag cb)
{
	call_status_cb = cb;
}

static int usb_hid_tx(u8_t *buf, u16_t len)
{
	u32_t wrote, timeout = 0;
	u8_t speed_mode = usb_device_speed();

	/* wait one interval at most, unit: 125us */
	if (speed_mode == USB_SPEED_HIGH) {
	      timeout = (1 << (CONFIG_HID_INTERRUPT_EP_INTERVAL_HS - 1))/8 + 1;
	} else if (speed_mode == USB_SPEED_FULL || speed_mode == USB_SPEED_LOW) {
	      timeout = CONFIG_HID_INTERRUPT_EP_INTERVAL_FS + 1;
	}

	k_sem_take(&hid_write_sem, K_MSEC(timeout));

	return hid_int_ep_write(buf, len, &wrote);
}

static int usb_hid_tx_command(u8_t hid_cmd)
{
	u8_t data[HID_SIZE_CONSUMER], ret;

	memset(data, 0, sizeof(data));
	data[0] = REPORT_ID_6;
	data[1] = hid_cmd;
	ret = usb_hid_tx(data, sizeof(data));
	if (ret == 0) {
			memset(data, 0, sizeof(data));
			data[0] = REPORT_ID_6;
			ret = usb_hid_tx(data, sizeof(data));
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

#ifdef CONFIG_HID_INTERRUPT_OUT
static void usb_hid_out_ready_cb(uint32_t *ret_bytes)
{
	int ret;
	u32_t read_bytes;

	LOG_DBG("usb_hid_out_ready_cb:%d", *ret_bytes);

	switch (usb_hid_out_buf[0]) {
		case REPORT_ID_5:
			LOG_DBG("self-defind-key:");
			for (int i = 0; i < *ret_bytes; i++) {
				LOG_DBG("usb_hid_out_buf[%d] = 0x%02x", i, usb_hid_out_buf[i]);
			}
		break;

		case REPORT_ID_4:
			LOG_DBG("kbd-out-report:");
			for (int i = 0; i < *ret_bytes; i++) {
				LOG_DBG("usb_hid_out_buf[%d] = 0x%02x", i, usb_hid_out_buf[i]);
			}
		break;
	}

	/* start DMA for the next transfer. */
	memset(usb_hid_out_buf, 0, sizeof(usb_hid_out_buf));
	ret=hid_int_ep_read(usb_hid_out_buf, CONFIG_HID_MAX_PAYLOAD_SIZE, &read_bytes);
}
#endif

static int usb_hid_debug_cb(struct usb_setup_packet *setup, s32_t *len,
	     u8_t **data)
{
	LOG_DBG("Debug callback");

	return -ENOTSUP;
}

static void usb_hid_in_ready_cb(uint32_t *ret_bytes)
{
	LOG_DBG("usb_hid_in_ready_cb");
	k_sem_give(&hid_write_sem);
}

/*
 * Self-defined protocol via set_report
 */
static int usb_hid_set_report(struct usb_setup_packet *setup, s32_t *len,
				u8_t **data)
{
	u8_t *temp_data = *data;

	LOG_DBG("temp_data[0]: 0x%04x\n", temp_data[0]);
	LOG_DBG("temp_data[1]: 0x%04x\n", temp_data[1]);
	LOG_DBG("temp_data[2]: 0x%04x\n", temp_data[2]);

	g_recv_report = (temp_data[2] << 16) | (temp_data[1] << 8) | temp_data[0];

	LOG_DBG("g_recv_report:0x%04x\n", g_recv_report);

	if (call_status_cb) {
			call_status_cb(g_recv_report);
	}

	return 0;
}

static void usb_hid_status_cb(enum usb_dc_status_code status, u8_t *param)
{
	static u8_t alt_setting, iface;
	uint32_t read_bytes;

	/* Check the USB status and do needed action if required */
	switch (status) {
	case USB_DC_ERROR:
		LOG_INF("USB hid device error");
		break;
	case USB_DC_RESET:
		LOG_INF("USB hid device reset detected");
		break;
	case USB_DC_CONNECTED:
		LOG_INF("USB hid device connected");
		break;
	case USB_DC_CONFIGURED:
		LOG_INF("USB hid device configured");
		LOG_INF("hid-start the first DMA transfer");
		/* start the first DMA transfer for out endpoint. */
#ifdef CONFIG_HID_INTERRUPT_OUT
		hid_int_ep_read(usb_hid_out_buf, CONFIG_HID_MAX_PAYLOAD_SIZE, &read_bytes);
#endif
		break;
	case USB_DC_DISCONNECTED:
		LOG_INF("USB hid device disconnected");
		break;
	case USB_DC_SUSPEND:
		LOG_INF("USB hid device suspended");
		break;
	case USB_DC_RESUME:
		LOG_INF("USB hid device resumed");
		break;
	case USB_DC_HIGHSPEED:
		LOG_INF("USB hid device stack work in high-speed mode");
		break;
	case USB_DC_INTERFACE:
		LOG_INF("hid-USB_DC_INTERFACE");
		iface = *(u16_t *)param >> 8;
		alt_setting = *(u16_t *)param & 0xff;
		LOG_INF("iface: %d, alt_setting: %d\n", iface, alt_setting);
//#ifdef CONFIG_HID_INTERRUPT_OUT
//		hid_int_ep_read(usb_hid_out_buf, CONFIG_HID_MAX_PAYLOAD_SIZE, &read_bytes);
//#endif
		break;
	case USB_DC_UNKNOWN:
	default:
		LOG_INF("USB hid unknown state");
		break;
	}
}

static const struct hid_ops ops = {
	.get_report = usb_hid_debug_cb,
	.get_idle = usb_hid_debug_cb,
	.get_protocol = usb_hid_debug_cb,
	.set_report = usb_hid_set_report,
	.set_idle = usb_hid_debug_cb,
	.set_protocol = usb_hid_debug_cb,
	.int_in_ready = usb_hid_in_ready_cb,
#ifdef CONFIG_HID_INTERRUPT_OUT
	.int_out_ready = usb_hid_out_ready_cb,
#endif
	.cb_usb_status = usb_hid_status_cb,
};

int usb_hid_dev_init(void)
{
	/* register hid report desc to HID core */
	usb_hid_register_device(hid_report_desc, CONFIG_HID_REPORT_DESC_SIZE, &ops);

	k_sem_init(&hid_write_sem, 1, 1);

	/* USB HID initialize */
	return usb_hid_composite_dev_init();
}

/*
 * media key value control
 * Examples:
 *     hid key dec
 *     hid key inc
 *     hid key next
 *     hid key pre
 *     hid key pause
 */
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
	}
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_hid_media,
	SHELL_CMD(hid, NULL, "hid media key control", shell_hid_media_key_trl),
);

SHELL_CMD_REGISTER(key, &usb_hid_media, "hid media key ctrl", NULL);

