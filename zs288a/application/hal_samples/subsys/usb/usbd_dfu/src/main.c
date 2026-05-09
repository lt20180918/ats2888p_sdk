/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/drivers/flash.h>
#include <drivers/nvram_config.h>
#include <soc.h>
#include "usbd_core.h"
#include "usbd_dfu.h"
#include "usbd_cdc_acm.h"

#define USB0_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))
#define SPINOR        DT_NODELABEL(spinor)

#define USBD_VID           0x10D6
#define USBD_PID           0xfff0
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#define CDC_IN_EP  0x81
#define CDC_OUT_EP 0x02
#define CDC_INT_EP 0x83

#ifdef CONFIG_USB_HS
#define CDC_MAX_MPS 512
#else
#define CDC_MAX_MPS 64
#endif

// #define FLASH_DESC_STR "@RAM   /0x000000/30*04Ke"
#define FLASH_DESC_STR  "@FLASH /0x400000/512*04Kg"
#define USB_CONFIG_SIZE (9 + 9 + 9)
#define USB_RUN_IN_TIME_CONFIG_SIZE (9 + 9 + 9 + 66)
#define CONFIG_USB_DFU_ATTRIBUTES   (DFU_ATTR_WILL_DETACH | DFU_ATTR_CAN_UPLOAD | DFU_ATTR_CAN_DNLOAD)

extern struct usbd_interface *usbd_dfu_init_intf(struct usbd_interface *intf);

const uint8_t device_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0200, 0x01),
};

static uint8_t config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x01, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    DFU_DESCRIPTOR_INIT(0x00, DFU_PROTOCOL_MODE, CONFIG_USB_DFU_ATTRIBUTES),
};

static uint8_t run_in_time_config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_RUN_IN_TIME_CONFIG_SIZE, 0x03, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    DFU_DESCRIPTOR_INIT(0x00, DFU_PROTOCOL_RUNTIME, CONFIG_USB_DFU_ATTRIBUTES),
    CDC_ACM_DESCRIPTOR_INIT(0x01, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, CDC_MAX_MPS, 0x02),
};

static const uint8_t device_quality_descriptor[] = {
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x02, 0x02, 0x01, 0x40, 0x01, 0x00,
};

static const char *string_descriptors[] = {
    (const char[]){0x09, 0x04}, /* Langid */
    "Actions",                  /* Manufacturer */
    "Dfu Actions",              /* Product */
    "2025123456",               /* Serial Number */
    FLASH_DESC_STR,
};

static const uint8_t *device_descriptor_callback(uint8_t speed)
{
    return device_descriptor;
}

static const uint8_t *config_descriptor_callback(uint8_t speed)
{
    return config_descriptor;
}

static const uint8_t *config_run_time_descriptor_callback(uint8_t speed)
{
    return run_in_time_config_descriptor;
}

static const uint8_t *device_quality_descriptor_callback(uint8_t speed)
{
    return device_quality_descriptor;
}

static const char *string_descriptor_callback(uint8_t speed, uint8_t index)
{
    if (index >= ARRAY_SIZE(string_descriptors)) {
        return NULL;
    }
    return string_descriptors[index];
}

static const uint8_t *other_speed_descriptor_callback(uint8_t speed)
{
    return NULL;
}

const struct usb_descriptor dfu_run_time_descriptor = {
    .device_descriptor_callback = device_descriptor_callback,
    .config_descriptor_callback = config_run_time_descriptor_callback,
    .device_quality_descriptor_callback = device_quality_descriptor_callback,
    .string_descriptor_callback = string_descriptor_callback,
    .other_speed_descriptor_callback = other_speed_descriptor_callback
};

const struct usb_descriptor dfu_descriptor = {
    .device_descriptor_callback = device_descriptor_callback,
    .config_descriptor_callback = config_descriptor_callback,
    .device_quality_descriptor_callback = device_quality_descriptor_callback,
    .string_descriptor_callback = string_descriptor_callback,
    .other_speed_descriptor_callback = other_speed_descriptor_callback
};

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
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

struct usbd_interface intf0;
const struct device *dev = NULL;

struct dfu_flash_work {
    struct k_work work; // 必须作为第一个成员
    uint32_t addr;
    uint32_t buf;
    uint32_t len;
    uint8_t op;
};

enum {
    FLASH_OP_READ = 0,
    FLASH_OP_WRITE = 1,
    FLASH_OP_ERASE = 2,
    OP_RUNTIME_MODE = 3,
    OP_DFU_MODE,
};

static struct dfu_flash_work dfu_flash_op_work;

static dfu_mode_t usbd_dfu_mode = DFU_MODE_RUNTIME;

static void dfu_flash_opr_work(struct k_work *work)
{
    int ret = 0;
    struct dfu_flash_work *flash_work = CONTAINER_OF(work, struct dfu_flash_work, work);

    printk("flash_work->op=%d, addr:0x%x, buf:0x%x, len:%d\n", flash_work->op, flash_work->addr,
           flash_work->buf, flash_work->len);
    switch (flash_work->op) {
    case FLASH_OP_READ:
        ret = flash_read(dev, flash_work->addr, (uint32_t *)flash_work->buf, flash_work->len);
        break;

    case FLASH_OP_WRITE:
        ret = flash_write(dev, flash_work->addr, (uint32_t *)flash_work->buf, flash_work->len);
        if (ret < 0) {
            usbd_dfu_dnload_state_set(DFU_DNLOAD_STATE_ERROR);
        } else {
            usbd_dfu_dnload_state_set(DFU_DNLOAD_STATE_DONE);
        }
        break;

    case FLASH_OP_ERASE:
        ret = flash_erase(dev, flash_work->addr, flash_work->len);
        break;

    case OP_RUNTIME_MODE:
        usbd_dfu_mode = DFU_MODE_RUNTIME;
	    nvram_config_set("dfu_mode", &usbd_dfu_mode, sizeof(usbd_dfu_mode)); 
        sys_pm_reboot(REBOOT_TYPE_NORMAL);
        break;

    case OP_DFU_MODE:
        usbd_dfu_mode = DFU_MODE_UPGRADE;
	    nvram_config_set("dfu_mode", &usbd_dfu_mode, sizeof(usbd_dfu_mode));
        sys_pm_reboot(REBOOT_TYPE_NORMAL);
    default:
        break;
    }
    printk("flash_work->op=%d end\n", flash_work->op);
}

void dfu_flash_init(uint8_t busid, uintptr_t reg_base)
{
    dev = DEVICE_DT_GET(SPINOR);
    if (dev == NULL) {
        USB_LOG_ERR("Device not found\r\n");
    }
    k_work_init(&dfu_flash_op_work.work, dfu_flash_opr_work);

    nvram_config_get("dfu_mode", &usbd_dfu_mode, sizeof(usbd_dfu_mode));
    usbd_dfu_mode_set(usbd_dfu_mode);

    if (usbd_dfu_mode == DFU_MODE_RUNTIME) {
        usbd_desc_register(busid, &dfu_run_time_descriptor);
    } else if (usbd_dfu_mode == DFU_MODE_UPGRADE) {
        usbd_desc_register(busid, &dfu_descriptor);
    }
    usbd_add_interface(busid, usbd_dfu_init_intf(&intf0));
    usbd_initialize(busid, reg_base, usbd_event_handler);
}

uint8_t *usbd_dfu_read_flash(uint8_t *src, uint8_t *dest, uint32_t len)
{
    printk("dfu_read_flash,src:%p, dest:%p, len:%d\n", src, dest, len);

    dfu_flash_op_work.op = FLASH_OP_READ;
    dfu_flash_op_work.addr = (uint32_t)src;
    dfu_flash_op_work.buf = (uint32_t)dest;
    dfu_flash_op_work.len = len;
    // k_work_submit(&dfu_flash_op_work.work);
    flash_read(dev, dfu_flash_op_work.addr, (uint32_t *)dfu_flash_op_work.buf,
               dfu_flash_op_work.len);
    return dest;
}

uint16_t usbd_dfu_write_flash(uint8_t *src, uint8_t *dest, uint32_t len)
{
    printk("dfu_write_flash,src:%p, dest:%p, len:%d\n", src, dest, len);

    dfu_flash_op_work.op = FLASH_OP_WRITE;
    dfu_flash_op_work.addr = (uint32_t)dest;
    dfu_flash_op_work.buf = (uint32_t)src;
    dfu_flash_op_work.len = len;

    usbd_dfu_dnload_state_set(DFU_DNLOAD_STATE_BUSY);
    k_work_submit(&dfu_flash_op_work.work);
    return 0;
}

uint16_t usbd_dfu_erase_flash(uint32_t add)
{
    printk("dfu_erase_flash,add:0x%x\n", add);

    dfu_flash_op_work.op = FLASH_OP_ERASE;
    dfu_flash_op_work.addr = add;
    dfu_flash_op_work.len = 4096;
    k_work_submit(&dfu_flash_op_work.work);
    return 0;
}

void usbd_dfu_leave(void)
{
    printk("dfu_leave\n");
    dfu_flash_op_work.op = OP_RUNTIME_MODE;
    k_work_submit(&dfu_flash_op_work.work);
}

void usbd_dfu_detach(void)
{
    printk("usbd_dfu_detach\n");
    if (usbd_dfu_mode == DFU_MODE_RUNTIME) {
        dfu_flash_op_work.op = OP_DFU_MODE;
    } else {
        dfu_flash_op_work.op = OP_RUNTIME_MODE;
    }
    k_work_submit(&dfu_flash_op_work.work);    
}

int main()
{
    dfu_flash_init(0, USB0_REG_BASE);
    while (1) {
        k_sleep(K_MSEC(1000));
    }
}
