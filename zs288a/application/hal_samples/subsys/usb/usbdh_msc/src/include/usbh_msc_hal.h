/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __USBH_MSC_HAL_H__
#define __USBH_MSC_HAL_H__

#include "usbd_core.h"
#include "usb_msc.h"

int fs_test_main(void);
void usbh_fs_unmount(void);

#endif /* __USBH_MSC_HAL_H__ */
