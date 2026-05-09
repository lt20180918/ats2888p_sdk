/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __USB_HID_HAL_H__
#define __USB_HID_HAL_H__

/*!< report descriptor size */
#define HID_DEV_REPORT_DESC_SIZE 35
#define REPORT_ID_6              6
#define HID_SIZE_CONSUMER        2

/*!< hid device report descriptor */
static const uint8_t hid_dev_report_desc[HID_DEV_REPORT_DESC_SIZE] = {
    /*
     * Report ID: 6
     * USB Audio Volume Control
     */
    0x05, 0x0c,        /* USAGE_PAGE (Consumer) */
    0x09, 0x01,        /* USAGE (Consumer Control) */
    0xa1, 0x01,        /* COLLECTION (Application) */
    0x85, REPORT_ID_6, /* Report ID*/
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

int usb_hid_pause_play(void);
int usb_hid_volume_down(void);
int usb_hid_volume_up(void);
int usb_hid_play_next(void);
int usb_hid_play_prev(void);

#endif /* __USB_HID_HAL_H__ */