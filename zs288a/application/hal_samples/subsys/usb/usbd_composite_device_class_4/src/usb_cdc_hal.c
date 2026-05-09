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

#include "usb_composite_dev_desc.h"
#include "usb_cdc_hal.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usb_composite_cdc_hal, LOG_LEVEL_INF);

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

static struct k_sem cdc_write_sem;
static struct k_sem cdc_read_sem;
static u32_t read_ret_bytes;
static u32_t write_ret_bytes;

void usbd_cdc_acm_bulk_out(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    USB_LOG_INFO("actual out len:%d\r\n", nbytes);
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

        *ret_bytes = 1;
    }

    return 0;
}

static struct usbd_interface intf0;
static struct usbd_interface intf1;

void cdc_acm_init(uint8_t busid)
{
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf0));
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf1));
    usbd_add_endpoint(busid, &cdc_out_ep);
    usbd_add_endpoint(busid, &cdc_in_ep);

    k_sem_init(&cdc_write_sem, 0, 1);
    k_sem_init(&cdc_read_sem, 0, 1);
}
