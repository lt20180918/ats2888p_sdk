/*
 * Copyright (c) 2018 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __UACV1_HAL_H__
#define __UACV1_HAL_H__
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <stream.h>

typedef enum {
    UAC_EVE_STREAM_START,
    UAC_EVE_STREAM_STOP,
    UAC_EVE_STREAM_PAUSE,
    UAC_EVE_STREAM_RESUME,
    UAC_EVE_HOST_MUTE,
    UAC_EVE_HOST_UNMUTE,
    UAC_EVE_HOST_VOL_CHANGE,
    UAC_EVE_SWITCH_CDC_ENUM,
    UAC_EVE_SWITCH_ADFU,
} uac_event_e;

typedef void (*uac_event_cb_t)(uac_event_e event, int param, uint8_t chan_num);

int usb_hid_pause_play(void);
int usb_hid_volume_down(void);
int usb_hid_volume_up(void);
int usb_hid_play_next(void);
int usb_hid_play_prev(void);

int uac_set_download_stream(io_stream_t stream);
int uac_set_upload_stream(io_stream_t stream);

int uac_hal_init(uac_event_cb_t cb);
int uac_hal_deinit(void);

#endif /* __UACV1_HAL_H__ */

