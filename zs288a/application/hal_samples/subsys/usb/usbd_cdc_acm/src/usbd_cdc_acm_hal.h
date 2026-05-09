#ifndef __USBD_CDC_ACM_HAL_H__
#define __USBD_CDC_ACM_HAL_H__

void cdc_acm_init(uint8_t busid);
void cdc_acm_deinit(uint8_t busid);
bool usb_cdc_dev_configured(void);

int usbd_cdc_ep_read(u8_t *read_buffer, u32_t read_len, u32_t *ret_bytes, int32_t timeout);
int usbd_cdc_ep_write(u8_t *write_buffer, u32_t write_len, u32_t *ret_bytes, u32_t timeout);

#endif /* __USBD_CDC_ACM_HAL_H__ */
