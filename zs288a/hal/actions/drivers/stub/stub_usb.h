#ifndef STUB_USB_H
#define STUB_USB_H


#include "usbd_core.h"
#include "usbd_cdc_acm.h"

int usb_stub_init(void);
int usb_stub_exit(void);
int usb_stub_ep_read(u8_t *data_buf, u32_t data_len, u32_t timeout);
int usb_stub_ep_write(const u8_t *data, u32_t data_len, u32_t timeout);
bool whether_usb_stub_drv_ready(void);









#endif