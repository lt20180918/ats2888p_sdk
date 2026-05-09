/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __USB_CDC_ACM_HAL_H__
#define __USB_CDC_ACM_HAL_H__

void cdc_acm_init(uint8_t busid);

int usbd_cdc_ep_read(u8_t *read_buffer, u32_t read_len, u32_t *ret_bytes, int32_t timeout);
int usbd_cdc_ep_write(u8_t *write_buffer, u32_t write_len, u32_t *ret_bytes, u32_t timeout);
#endif /* __USB_CDC_ACM_HAL_H__ */
