/*
 *  Copyright (c) 2016 Actions Corporation
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions are met:
 *
 *  1. Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *  2. Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 *  3. The name of the author may not be used to endorse or promote products
 *     derived from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 *  IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 *  OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 *  IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 *  INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 *  NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 *  DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 *  THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 *  (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 *  THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/**
 * @file
 * @brief USB host controller APIs
 *
 * This file contains the USB host controller APIs. All host controller
 * drivers should implement the APIs described in this file.
 */

#ifndef __USB_HC_H__
#define __USB_HC_H__

#include <device.h>

int usbh_aotg_enable(void);
int hc_disable(void);

int usb_hc_state_check(void);

int hc_get_device_descriptor(void *desc, void *setup, int len, uint8_t *read_len);
int hc_set_address(void *setup);
int hc_get_configuration(void *config, void *setup, int len, uint8_t *read_len);
int hc_set_configuration(void *setup);
int hc_config_endpoint(uint8_t ep_addr, uint8_t ep_attr, uint16_t ep_MaxPacket);
int hc_set_interface(void *setup);
int hc_get_stor_max_lun(void *setup, uint8_t *max_lun);
int hc_bulk_tranx_out(void *buf, uint32_t len);
int hc_bulk_tranx_in(void *buf, uint32_t len);
int hc_clear_feature(void *setup);

#endif /* __USB_HC_H__ */
