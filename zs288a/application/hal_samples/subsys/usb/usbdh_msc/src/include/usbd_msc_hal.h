/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __USBD_MSC_HAL_H__
#define __USBD_MSC_HAL_H__

#include "usbd_core.h"
#include "usb_msc.h"

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#define MSC_IN_EP  0x81
#define MSC_OUT_EP 0x02

#define USBD_VID           0x10D6
#define USBD_PID           0xFFFF
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#define USB_CONFIG_SIZE (9 + MSC_DESCRIPTOR_LEN)

#ifdef CONFIG_USB_HS
#define MSC_MAX_MPS 512
#else
#define MSC_MAX_MPS 64
#endif

void usbd_msc_dev_init(uint8_t busid, uintptr_t reg_base);
int usbd_msc_dev_deinit(void);

#endif /* __USBD_MSC_HAL_H__ */
