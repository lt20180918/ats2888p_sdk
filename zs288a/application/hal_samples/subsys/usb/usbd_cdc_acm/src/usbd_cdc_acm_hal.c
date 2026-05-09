/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <drivers/usb/usb_aotg_dc.h>

#include "usbd_core.h"
#include "usbd_cdc_acm.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usbd_cdc_acm_hal, LOG_LEVEL_INF);

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

/*!< endpoint address */
#define CDC_IN_EP  0x81
#define CDC_OUT_EP 0x02
#define CDC_INT_EP 0x83

#define USBD_VID           0x10D6
#define USBD_PID           0xFFFF
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

/*!< config descriptor size */
#define USB_CONFIG_SIZE (9 + CDC_ACM_DESCRIPTOR_LEN)

#ifdef CONFIG_USB_HS
#define CDC_MAX_MPS 512
#else
#define CDC_MAX_MPS 64
#endif

/*!< global descriptor */
static const uint8_t cdc_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0xEF, 0x02, 0x01, USBD_VID, USBD_PID, 0x0100, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x02, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    CDC_ACM_DESCRIPTOR_INIT(0x00, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, CDC_MAX_MPS, 0x02),

    ///////////////////////////////////////
    /// string0 descriptor
    ///////////////////////////////////////
    USB_LANGID_INIT(USBD_LANGID_STRING),
    ///////////////////////////////////////
    /// string1 descriptor
    ///////////////////////////////////////
    0x10,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'A', 0x00,                  /* wcChar0 */
    'c', 0x00,                  /* wcChar1 */
    't', 0x00,                  /* wcChar2 */
    'i', 0x00,                  /* wcChar3 */
    'o', 0x00,                  /* wcChar4 */
    'n', 0x00,                  /* wcChar5 */
    's', 0x00,                  /* wcChar6 */

    ///////////////////////////////////////
    /// string2 descriptor
    ///////////////////////////////////////
    0x18,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'U', 0x00,                  /* wcChar0 */
    'S', 0x00,                  /* wcChar1 */
    'B', 0x00,                  /* wcChar2 */
    ' ', 0x00,                  /* wcChar3 */
    'C', 0x00,                  /* wcChar4 */
    'D', 0x00,                  /* wcChar5 */
    'C', 0x00,                  /* wcChar6 */
    '-', 0x00,                  /* wcChar7 */
    'A', 0x00,                  /* wcChar8 */
    'C', 0x00,                  /* wcChar9 */
    'M', 0x00,                  /* wcChar10 */

    ///////////////////////////////////////
    /// string3 descriptor
    ///////////////////////////////////////
    0x16,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    '2', 0x00,                  /* wcChar0 */
    '0', 0x00,                  /* wcChar1 */
    '2', 0x00,                  /* wcChar2 */
    '2', 0x00,                  /* wcChar3 */
    '1', 0x00,                  /* wcChar4 */
    '2', 0x00,                  /* wcChar5 */
    '3', 0x00,                  /* wcChar6 */
    '4', 0x00,                  /* wcChar7 */
    '5', 0x00,                  /* wcChar8 */
    '6', 0x00,                  /* wcChar9 */

#ifdef CONFIG_USB_HS
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x02, 0x02, 0x01, 0x40, 0x01, 0x00,
#endif
    0x00};

static struct k_sem cdc_write_sem;
static struct k_sem cdc_read_sem;
static u32_t read_ret_bytes;
static u32_t write_ret_bytes;

#define USB_CDC_DEV_ENABLED    BIT(0)
#define USB_CDC_DEV_CONFIGURED BIT(1)
static u8_t usb_cdc_state;

bool usb_cdc_dev_configured(void)
{
    return usb_cdc_state & USB_CDC_DEV_CONFIGURED;
}

static void usbd_event_handler(uint8_t busid, uint8_t event)
{
    switch (event) {
    case USBD_EVENT_RESET:
        break;
    case USBD_EVENT_CONNECTED:
        break;
    case USBD_EVENT_DISCONNECTED:
        break;
    case USBD_EVENT_RESUME:
        break;
    case USBD_EVENT_SUSPEND:
        break;
    case USBD_EVENT_CONFIGURED:
        usb_cdc_state |= USB_CDC_DEV_CONFIGURED;
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

void usbd_cdc_acm_bulk_out(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    USB_LOG_INFO("actual out len:%d", nbytes);
    read_ret_bytes = nbytes;
    k_sem_give(&cdc_read_sem);
}

void usbd_cdc_acm_bulk_in(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    USB_LOG_INFO("actual in len:%d\r\n", nbytes);
    write_ret_bytes = nbytes;
    k_sem_give(&cdc_write_sem);
}

/*!< endpoint call back */
struct usbd_endpoint cdc_out_ep = {.ep_addr = CDC_OUT_EP, .ep_cb = usbd_cdc_acm_bulk_out};

struct usbd_endpoint cdc_in_ep = {.ep_addr = CDC_IN_EP, .ep_cb = usbd_cdc_acm_bulk_in};

int usbd_cdc_ep_read(u8_t *read_buffer, u32_t read_len, u32_t *ret_bytes, int32_t timeout)
{
    int ret;

    ret = usbd_ep_start_read(0, CDC_OUT_EP, read_buffer, read_len);
    if (ret < 0) {
        LOG_ERR("cdc read error: %d", ret);
        return ret;
    }

    if (timeout == -1) {
        ret = k_sem_take(&cdc_read_sem, K_FOREVER);
    } else {
        ret = k_sem_take(&cdc_read_sem, K_MSEC(timeout));
    }

    if (ret != 0) {
        LOG_ERR("cdc read timeout: %d", timeout);
        return -ETIME;
    }

    *ret_bytes = read_ret_bytes;

    return 0;
}

int usbd_cdc_ep_write(u8_t *write_buffer, u32_t write_len, u32_t *ret_bytes, u32_t timeout)
{
    int ret;
    u8_t need_zero = 0;
    u8_t zero;
    if (write_len % CDC_MAX_MPS == 0) {
        need_zero = 1;
    }

    ret = usbd_ep_start_write(0, CDC_IN_EP, write_buffer, write_len);
    if (ret < 0) {
        LOG_ERR("cdc write error: %d", ret);
        return ret;
    }

    if (k_sem_take(&cdc_write_sem, K_MSEC(timeout)) != 0) {
        LOG_ERR("cdc write timeout: %d", timeout);
        return -ETIME;
    }

    *ret_bytes = write_ret_bytes;

    /* send the last package */
    if (need_zero) {
        ret = usbd_ep_start_write(0, CDC_IN_EP, &zero, 0);
        if (ret < 0) {
            LOG_ERR("cdc write error: %d", ret);
            return ret;
        }

        ret = k_sem_take(&cdc_write_sem, K_FOREVER);
        if (ret != 0) {
            LOG_ERR("cdc write zero timeout");
            return -ETIME;
        }

        *ret_bytes = write_len;
    }

    return 0;
}

static struct usbd_interface intf0;
static struct usbd_interface intf1;

void cdc_acm_init(uint8_t busid)
{

    usbd_desc_register(busid, cdc_descriptor);
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf0));
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf1));
    usbd_add_endpoint(busid, &cdc_out_ep);
    usbd_add_endpoint(busid, &cdc_in_ep);
    usbd_initialize(busid, USB_REG_BASE, usbd_event_handler);

    k_sem_init(&cdc_write_sem, 0, 1);
    k_sem_init(&cdc_read_sem, 0, 1);

    usb_cdc_state |= USB_CDC_DEV_ENABLED;
}

void cdc_acm_deinit(uint8_t busid)
{
    usbd_deinitialize(busid);
    usb_cdc_state = 0;
}
