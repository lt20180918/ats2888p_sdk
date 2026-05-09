/***************************************************************************
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.

 * Author: hujunhua<hujunhua@actions-semi.com>
 *
 * Description:    usb stub
 *
 ****************************************************************************
 */

#include "stub_usb.h"
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>

/**********************************/
#include <drivers/usb/usb_aotg_dc.h>

#include "usbd_core.h"
#include "usbd_cdc_acm.h"

#define USB_REG_BASE	DT_REG_ADDR(DT_NODELABEL(usb))

#define STUB_HS_EP_MPS 512
#define STUB_FS_EP_MPS 64

#define USB_STUB_TIMEOUT_FOREVER  ((u32_t)-1)

enum{
	USB_CDC_DEV_ENABLED	= BIT(0),
	USB_CDC_DEV_CONFIGURED = BIT(1),
};

typedef struct{
	uint16_t actual_write_len;
	uint16_t actual_read_len;

	uint16_t stub_max_ep_mps;
	uint8_t out_ep;
	uint8_t in_ep;
	uint8_t busid;
	uint8_t usb_cdc_state;

	struct k_sem stub_write_sem;
	struct k_sem stub_read_sem;

}stub_usb_t;


static bool stub_configured;
static stub_usb_t stub_usb_context = {0};

/*****************************************************************************/

/*!< endpoint address */
#define CDC_IN_EP  0x82
#define CDC_OUT_EP 0x01
#define CDC_INT_EP 0x83

#define USBD_VID           0xFFFF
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
    0x14,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'C', 0x00,                  /* wcChar0 */
    'h', 0x00,                  /* wcChar1 */
    'e', 0x00,                  /* wcChar2 */
    'r', 0x00,                  /* wcChar3 */
    'r', 0x00,                  /* wcChar4 */
    'y', 0x00,                  /* wcChar5 */
    'U', 0x00,                  /* wcChar6 */
    'S', 0x00,                  /* wcChar7 */
    'B', 0x00,                  /* wcChar8 */
    ///////////////////////////////////////
    /// string2 descriptor
    ///////////////////////////////////////
    0x26,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'C', 0x00,                  /* wcChar0 */
    'h', 0x00,                  /* wcChar1 */
    'e', 0x00,                  /* wcChar2 */
    'r', 0x00,                  /* wcChar3 */
    'r', 0x00,                  /* wcChar4 */
    'y', 0x00,                  /* wcChar5 */
    'U', 0x00,                  /* wcChar6 */
    'S', 0x00,                  /* wcChar7 */
    'B', 0x00,                  /* wcChar8 */
    ' ', 0x00,                  /* wcChar9 */
    'C', 0x00,                  /* wcChar10 */
    'D', 0x00,                  /* wcChar11 */
    'C', 0x00,                  /* wcChar12 */
    ' ', 0x00,                  /* wcChar13 */
    'D', 0x00,                  /* wcChar14 */
    'E', 0x00,                  /* wcChar15 */
    'M', 0x00,                  /* wcChar16 */
    'O', 0x00,                  /* wcChar17 */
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
    0x0a,
    USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER,
    0x00,
    0x02,
    0x02,
    0x02,
    0x01,
    0x40,
    0x01,
    0x00,
#endif
    0x00
};

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[CDC_MAX_MPS]; /* 2048 is only for test speed , please use CDC_MAX_MPS for common*/
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[CDC_MAX_MPS];


volatile static bool ep_tx_busy_flag = false;
volatile static uint8_t dtr_enable = 0;

/*这个接口需要封装一个到application给tool调用*/
bool whether_usb_stub_drv_ready(void)
{
    return stub_usb_context.usb_cdc_state & USB_CDC_DEV_CONFIGURED;
}

static void usbd_event_handler(uint8_t busid, uint8_t event)
{
	printk("usbd event handler: %d\n", event);
    switch (event)
	{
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
			printk("usbd config\n");
			stub_usb_context.usb_cdc_state |= USB_CDC_DEV_CONFIGURED;
            /* setup first out ep read transfer */
            //usbd_ep_start_read(busid, CDC_OUT_EP, read_buffer, CDC_MAX_MPS);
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
//  USB_LOG_RAW("actual out len:%d\r\n", nbytes);
	stub_usb_context.actual_read_len = nbytes;

	k_sem_give(&stub_usb_context.stub_read_sem);

    /* setup next out ep read transfer */
    //usbd_ep_start_read(busid, CDC_OUT_EP, read_buffer, 2048);
}

void usbd_cdc_acm_bulk_in(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
//  USB_LOG_RAW("actual in len:%d\r\n", nbytes);
	stub_usb_context.actual_write_len = nbytes;
	k_sem_give(&stub_usb_context.stub_write_sem);
}

/*!< endpoint call back */
struct usbd_endpoint cdc_out_ep = {
    .ep_addr = CDC_OUT_EP,
    .ep_cb = usbd_cdc_acm_bulk_out
};

struct usbd_endpoint cdc_in_ep = {
    .ep_addr = CDC_IN_EP,
    .ep_cb = usbd_cdc_acm_bulk_in
};

static struct usbd_interface intf0;
static struct usbd_interface intf1;

void cdc_acm_init(uint8_t busid, uintptr_t reg_base)
{
    usbd_desc_register(busid, cdc_descriptor);
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf0));
    usbd_add_interface(busid, usbd_cdc_acm_init_intf(busid, &intf1));
    usbd_add_endpoint(busid, &cdc_out_ep);
    usbd_add_endpoint(busid, &cdc_in_ep);
    usbd_initialize(busid, reg_base, usbd_event_handler);
}

/***************************************************************************/
int usb_stub_ep_write(const u8_t *data_buf, u32_t data_len, u32_t timeout)
{
	if (!whether_usb_stub_drv_ready()){
		printk("stub usb not enable\n");
		return -1;
	}

	u32_t write_len = 0;
	bool need_zlp = false;
	u32_t total_write_len = 0;
 	int ret;
	/* Currently, the CDC class supports only one usb controller */
	uint8_t busid = CONFIG_USB_CDC_BUSID;

	if(data_len > 0 && (data_len % stub_usb_context.stub_max_ep_mps) == 0){
		need_zlp = true;
	}

	while (data_len > 0)
	{
//      	printk("%s, left data_len: %d\n", __func__, data_len);

#ifdef CONFIG_USB_AOTG_DC_DMA
		write_len = data_len;
#else
		write_len = data_len > stub_usb_context.stub_max_ep_mps ? stub_usb_context.stub_max_ep_mps : data_len;
#endif
		/*写一笔数据*/
        ret = usbd_ep_start_write(stub_usb_context.busid, stub_usb_context.in_ep, data_buf, write_len);
		if(ret < 0){
			printk("cdc write error: %d\n", ret);
			usbd_ep_flush(busid, stub_usb_context.in_ep);
			return ret;
		}
		/*wait for in-ep completed*/
		if(timeout == USB_STUB_TIMEOUT_FOREVER) {
			ret = k_sem_take(&stub_usb_context.stub_read_sem, K_FOREVER);
		}
		else{
			ret = k_sem_take(&stub_usb_context.stub_write_sem,  K_MSEC(timeout));
		}
        if (-EAGAIN == ret) {
			printk("cdc write timeout: %d\n", timeout);
			usbd_ep_flush(busid, stub_usb_context.in_ep);
			return -ETIME;
		}

		if(0 == stub_usb_context.actual_write_len)
		{
			printk("STUB-USB: out-ep write len is 0?\n");
		}
		write_len = stub_usb_context.actual_write_len;
		stub_usb_context.actual_write_len = 0;

		data_len -= write_len;
		data_buf += write_len;
		total_write_len += write_len;

		if(0 == data_len && need_zlp){
			/* send zlp */
			usbd_ep_start_write(stub_usb_context.busid, stub_usb_context.in_ep, NULL, 0);
		}
	}

	return total_write_len;
}

int usb_stub_ep_read(u8_t *data_buf, u32_t data_len, u32_t timeout)
{
	if (!whether_usb_stub_drv_ready()){
		printk("stub usb not enable\n");
		return -1;
	}
	int ret;
	u32_t read_len = 0;
	int total_read_len = 0;
	/* Currently, the CDC class supports only one usb controller */
	uint8_t busid = CONFIG_USB_CDC_BUSID;

	while (data_len > 0)
	{
		read_len = data_len > stub_usb_context.stub_max_ep_mps ? stub_usb_context.stub_max_ep_mps : data_len;

		ret = usbd_ep_start_read(stub_usb_context.busid, stub_usb_context.out_ep, data_buf, read_len);
		if(0 != ret){
			printk("cdc read error\n");
			usbd_ep_flush(busid, stub_usb_context.out_ep);
			return ret;
		}

		/*wait for out-ep completed*/
		if(timeout == USB_STUB_TIMEOUT_FOREVER) {
			ret = k_sem_take(&stub_usb_context.stub_read_sem, K_FOREVER);
		} else {
			ret = k_sem_take(&stub_usb_context.stub_read_sem, K_MSEC(timeout));
		}
		/*if total_read_len < requested data_len, do not regard it as an error*/
		if (-EAGAIN == ret) {
			usbd_ep_flush(busid, stub_usb_context.out_ep);
			printk("cdc read timeout: %d\n", timeout);
			return (0 == total_read_len ? -ETIME : total_read_len);
		}

		if(0 == stub_usb_context.actual_read_len)
		{
			printk("STUB-USB: out-ep read len is 0?\n");
		}

		if (read_len != stub_usb_context.actual_read_len) {
			printk("%s, read_len: %d, actual read_Len: %d\n", __func__, read_len, stub_usb_context.actual_read_len);
			read_len = stub_usb_context.actual_read_len;
		}
		stub_usb_context.actual_read_len = 0;

		data_buf += read_len;
		data_len -= read_len;
		total_read_len += read_len;
	}

	/*in case of situation that requested data_len < "actual data length sent by PC"*/
	usbd_ep_flush(busid, stub_usb_context.out_ep);

	return total_read_len;
}

int usb_stub_init(void)
{
	stub_usb_context.in_ep = CDC_IN_EP;
	stub_usb_context.out_ep = CDC_OUT_EP;
	stub_usb_context.busid = 0;
	stub_usb_context.stub_max_ep_mps = CDC_MAX_MPS;

	int max_ep = usbd_get_ep_mps(stub_usb_context.busid, stub_usb_context.in_ep);
	printk("get max_ep_mps: %d\n CDC_MAX_MPS: %d\n", max_ep, CDC_MAX_MPS);

	k_sem_init(&stub_usb_context.stub_read_sem, 0, 1);
	k_sem_init(&stub_usb_context.stub_write_sem, 0, 1);

	cdc_acm_init(stub_usb_context.busid, USB_REG_BASE);

	stub_usb_context.usb_cdc_state |= USB_CDC_DEV_ENABLED;

	stub_configured = true;

	printk("usb stub init finished\n");
	return 0;
}

int usb_stub_exit(void)
{
	usbd_deinitialize(stub_usb_context.busid);
	stub_usb_context.usb_cdc_state = 0;
	return 0;
}




