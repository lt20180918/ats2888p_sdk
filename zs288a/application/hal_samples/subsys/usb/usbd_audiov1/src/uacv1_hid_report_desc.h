/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __UACV1_HID_REPORT_DESC_H__
#define __UACV1_HID_REPORT_DESC_H__

#include "usb_config.h"

/* usb hid audio volume control */
#define HID_AUDIO_REPORT_ID              1
#define HID_AUDIO_SIZE_CONSUMER          2
#define HID_AUDIO_REPORT_DESC_SIZE       35

/* usb hid vendor */
#ifdef CONFIG_USB_HID_VENDOR_REPORT
#define HID_VENDOR_REPORT_ID             2
#define HID_VENDOR_OUT_REPORT_CONSUMER   64
#define HID_VENDOR_IN_REPORT_CONSUMER    64
#define HID_VENDOR_REPORT_DESC_SIZE      27
#endif

/*!< report descriptor size */
#ifdef CONFIG_USB_HID_VENDOR_REPORT
#define HID_DEV_REPORT_DESC_SIZE (HID_AUDIO_REPORT_DESC_SIZE + HID_VENDOR_REPORT_DESC_SIZE)
#else
#define HID_DEV_REPORT_DESC_SIZE (HID_AUDIO_REPORT_DESC_SIZE)
#endif

/*!< hid device report descriptor */
static const uint8_t hid_dev_report_desc[HID_DEV_REPORT_DESC_SIZE] = {
    /*
     * Report ID: 1
     * USB Audio Volume Control
     */
    0x05, 0x0c,        /* USAGE_PAGE (Consumer) */
    0x09, 0x01,        /* USAGE (Consumer Control) */
    0xa1, 0x01,        /* COLLECTION (Application) */
    0x85, HID_AUDIO_REPORT_ID, /* Report ID*/
    0x15, 0x00,        /* Logical Minimum (0x00) */
    0x25, 0x01,        /* Logical Maximum (0x01) */
    0x09, 0xe9,        /* USAGE (Volume Up) */
    0x09, 0xea,        /* USAGE (Volume Down) */
    0x09, 0xe2,        /* USAGE (Mute) */
    0x09, 0xcd,        /* USAGE (Play/Pause) */
    0x09, 0xb5,        /* USAGE (Scan Next Track) */
    0x09, 0xb6,        /* USAGE (Scan Previous Track) */
    0x09, 0xb3,        /* USAGE (Fast Forward) */
    0x09, 0xb7,        /* USAGE (Stop) */
    0x75, 0x01,        /* Report Size (0x01) */
    0x95, 0x08,        /* Report Count (0x08) */
    0x81, 0x42,        /* Input() */
    0xc0,              /* END_COLLECTION */
#ifdef CONFIG_USB_HID_VENDOR_REPORT
	/*
	 * Report ID: 2
	 * User-defined: 63-byte input/output
	 */
	0x06, 0x01, 0xff,  /* USAGE_PAGE (Undefined) */
	0x09, 0x0,         /* USAGE (0) */
	0xa1, 0x80,        /* COLLECTION (Reserved) */
	0x85, HID_VENDOR_REPORT_ID,  /* Report ID */
	0x15, 0x00,        /* Logical Minimum (0x00) */
	0x26, 0xff, 0x00,  /* Logical Maximum (0x00ff) */
	0x75, 0x08,        /* Report Size (0x08) */
	0x95, 0x3f,        /* Report Count (0x3f) */
	0x09, 0x0,         /* USAGE (0) */
	0x81, 0x02,        /* Input (Data, Var, Abs) */
	0x09, 0x0,         /* USAGE (0) */
	0x91, 0x02,        /* Output (Data, Var, Abs) */
	0xc0,              /* END_COLLECTION */
#endif

};

/*
 * according to USB HID report descriptor.
 */
#define PLAYING_NEXTSONG   0x10
#define PLAYING_PREVSONG   0x20
#define PLAYING_VOLUME_INC 0x01
#define PLAYING_VOLUME_DEC 0x02
#define PLAYING_AND_PAUSE  0x08


void usb_hid_dev_init(uint8_t busid);

int usbd_hid_vendor_write(uint8_t *write_buffer, uint32_t write_len,  uint32_t *ret_bytes, int32_t timeout);
int usbd_hid_vendor_read(uint8_t *read_buffer, uint32_t read_len, uint32_t *ret_bytes, int32_t timeout);

typedef void (*usbd_hid_vendor_read_handler)(void);
void usbd_hid_vendor_read_callback_register(usbd_hid_vendor_read_handler cb);

#endif /* __UACV1_HID_REPORT_DESC_H__ */