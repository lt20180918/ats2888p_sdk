/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __UACV1_HAL_H__
#define __UACV1_HAL_H__
#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include "usb_uacv1_hal.h"
#include "usb_hid_hal.h"
#include "usb_msc_hal.h"
#include "usb_cdc_hal.h"

#define USB_DEV_ENABLED    BIT(0)
#define USB_DEV_CONFIGURED BIT(1)

typedef enum {
    UAC_EVE_STREAM_START,
    UAC_EVE_STREAM_STOP,
    UAC_EVE_STREAM_PAUSE,
    UAC_EVE_STREAM_RESUME,
    UAC_EVE_HOST_MUTE,
    UAC_EVE_HOST_UNMUTE,
    UAC_EVE_HOST_VOL_CHANGE,
} uac_event_e;

typedef void (*uac_event_cb_t)(uac_event_e event, int param, uint8_t chan_num);

int uac_hal_init(uac_event_cb_t cb);
bool usb_dev_status_configured(void);
int uac_hal_deinit(void);

#endif /* __UACV1_HAL_H__ */
