/*
* Copyright (c) 2024 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <drivers/input/input_dev.h>
#include <zephyr/logging/log.h>

#include "usbh_core.h"
#include "usbh_hid.h"

#include "HIDParser.h"

#define HIDINPUT_NODE DT_NODELABEL(usbhid_input)

LOG_MODULE_REGISTER(usbh_hid_input, CONFIG_SYS_LOG_INPUT_DEV_LEVEL);

#if DT_NODE_HAS_STATUS(HIDINPUT_NODE, okay)
struct usbh_hid_input_data {
    struct usbh_hid *hid;
    struct usb_osal_timer *int_timer;
    bool enabled;
    bool connected;
    HID_ReportInfo_t report_info;
    input_notify_t notify;
    uint8_t int_buffer[USB_INTR_EP_MPS_FS];
};

static struct usbh_hid_input_data hid_input_data = {
    .hid = NULL,
    .enabled = false,
    .connected = false,
};

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t g_report_descriptor[256];

/* Only Cumsumer Control or KeyBoard */
static uint32_t g_hid_page_array[] = {0x0C, 0x07};

static void print_hid_report_item(HID_ReportItem_t* ReportItem)
{
    LOG_DBG("\tReportID: %d", ReportItem->ReportID);
    LOG_DBG("\tCollectionPath: %p", ReportItem->CollectionPath);
    LOG_DBG("\tAttributes.Usage Page:0x%x Usage:0x%x", ReportItem->Attributes.Usage.Page, ReportItem->Attributes.Usage.Usage);
	LOG_DBG("\tAttributes.BitSize: %d", ReportItem->Attributes.BitSize);
	LOG_DBG("\tAttributes.Logical.Minimum: %d", ReportItem->Attributes.Logical.Minimum);
    LOG_DBG("\tAttributes.Logical.Maximum: %d", ReportItem->Attributes.Logical.Maximum);
	LOG_DBG("\tItemType: %d", ReportItem->ItemType);
    LOG_DBG("\tItemFlags: 0x%x", ReportItem->ItemFlags);
    LOG_DBG("\tValue: %d", ReportItem->Value);
    LOG_DBG("\tPreviousValue: %d", ReportItem->PreviousValue);
}

static void print_hid_report_collection_path(HID_CollectionPath_t* CollectionPath)
{
    LOG_DBG("CollectionPath: %p", CollectionPath);
    LOG_DBG("\tType %d", CollectionPath->Type);
    LOG_DBG("\tUsage Page:0x%x Usage:0x%x", CollectionPath->Usage.Page, CollectionPath->Usage.Usage);
    LOG_DBG("\tParent: %p", CollectionPath->Parent);
}

static void print_hid_report_info(HID_ReportInfo_t *report_info)
{
    for (int i = 0; i < HID_MAX_COLLECTIONS; i++) {
        HID_CollectionPath_t* CollectionPath = &report_info->CollectionPaths[i];
        if (CollectionPath->Usage.Page == 0 && CollectionPath->Usage.Usage == 0) {
            break;
        }
        print_hid_report_collection_path(CollectionPath);
    }
    LOG_DBG("HID Report Usage Table:");
    for (uint8_t ReportNumber = 0; ReportNumber < report_info->TotalReportItems; ReportNumber++)
	{
        HID_ReportItem_t* ReportItem = &report_info->ReportItems[ReportNumber];
        LOG_DBG("Usage Item #%d:", ReportNumber);
        print_hid_report_item(ReportItem);
    }
}

static void hid_get_input_value(HID_ReportItem_t* ReportItem, struct input_value *value)
{
    value->keypad.type = ReportItem->Attributes.Usage.Page;
    value->keypad.code = ReportItem->Attributes.Usage.Usage;
    value->keypad.value = ReportItem->Value;
}

static inline int hid_int_in_submit_urb(struct usbh_hid *hid, void *buffer, usbh_complete_callback_t callback, void *arg)
{
    usbh_int_urb_fill(&hid->intin_urb, hid->hport, hid->intin, buffer,
            USB_GET_MAXPACKETSIZE(hid->intin->wMaxPacketSize), 0, callback, arg);
    return usbh_submit_urb(&hid->intin_urb);
}

static void hid_int_complete_callback(void *arg, int nbytes)
{
    const struct device *dev = (const struct device *)arg;
    struct usbh_hid_input_data *input = (struct usbh_hid_input_data *)dev->data;
    struct input_value value;

    if (nbytes < 0) {
        if (nbytes == -USB_ERR_NAK) {
            /* Restart timer to submit urb again */
        } else {
            LOG_ERR("hid int submit err\r\n");
        }
        return;
    }

    //LOG_DBG();
    LOG_HEXDUMP_DBG(input->int_buffer, nbytes, "Hid Intr Recv:");

    uint8_t *buffer = input->int_buffer;
    while (nbytes > 0) {
        for (uint8_t ReportNumber = 0; ReportNumber < input->report_info.TotalReportItems; ReportNumber++)
        {
            HID_ReportItem_t* ReportItem = &input->report_info.ReportItems[ReportNumber];
            /* Update the report item value if it is contained within the current report */
	        if (!(USB_GetHIDReportItemInfo(buffer, ReportItem)))
		          continue;
            if (ReportItem->Value != ReportItem->PreviousValue) {
                hid_get_input_value(ReportItem, &value);
                input->notify((struct device *)dev, &value);
            }
        }
        uint16_t used_len = USB_GetHIDReportSize(&input->report_info, buffer[0], HID_REPORT_ITEM_In) + 1;
        nbytes -= used_len;
        buffer += used_len;
    }
}

static void hid_int_timeout(void *arg)
{
    int ret;
    const struct device *dev = (const struct device *)arg;
    struct usbh_hid_input_data *input = (struct usbh_hid_input_data *)dev->data;

    ret = hid_int_in_submit_urb(input->hid, input->int_buffer, hid_int_complete_callback, (struct device *)dev);
    if (ret < 0 && ret != -USB_ERR_BUSY) {
        LOG_ERR("USBH HID intin submit urb fail %d\r\n", ret);
    }
    if (input->enabled && input->connected) {
        usb_osal_timer_start(input->int_timer);
    }
}

static int _usbh_hid_input_probe(const struct device *dev, struct usbh_hid *hid_class)
{
    uint32_t period_ms;
    struct usbh_hid_input_data *input = (struct usbh_hid_input_data *)dev->data;
    input->hid = hid_class;
    if(input->hid == NULL) {
        return -ENODEV;
    }

    usbh_hid_get_report_descriptor(hid_class, g_report_descriptor, hid_class->report_size);
    if (USB_ProcessHIDReport(g_report_descriptor, hid_class->report_size , &input->report_info) == HID_PARSE_Successful) {
        print_hid_report_info(&input->report_info);
    }
    else {
        LOG_ERR("parser hid report descriptor fair\r\n");
    }

    period_ms = USBH_GET_URB_INTERVAL(hid_class->intin->bInterval, hid_class->hport->speed);
    input->int_timer = usb_osal_timer_create("hid_int_in", period_ms, hid_int_timeout, (void *)dev, 0);
    if (input->int_timer == NULL) {
        LOG_ERR("hid intin timer fail\r\n");
    }

    input->connected = true;
    if (input->enabled) {
        usb_osal_timer_start(input->int_timer);
        LOG_DBG("hid int in start, period %dms\r\n", period_ms);
    }
    return 0;
}

static void _usbh_hid_input_exit(const struct device *dev)
{
    struct usbh_hid_input_data *input = (struct usbh_hid_input_data *)dev->data;
    input->connected = false;
    usb_osal_timer_delete(input->int_timer);
    input->int_timer = NULL;
}

bool CALLBACK_HIDParser_FilterHIDReportItem(HID_ReportItem_t* const CurrentItem)
{
    bool ret = false;
    for (int i = 0; i < sizeof(g_hid_page_array); i++) {
        if (CurrentItem->Attributes.Usage.Page == g_hid_page_array[i]) {
            ret = true;
            break;
        }
    }
	return ret;
}

static int hid_input_usbh_init(const struct device *dev)
{
    return 0;
}

static void usbh_hid_input_enable(const struct device *dev)
{
    struct usbh_hid_input_data *input = dev->data;

    input->enabled = true;
    if (input->connected) {
        usb_osal_timer_start(input->int_timer);
    }
}

static void usbh_hid_input_disable(const struct device *dev)
{
    struct usbh_hid_input_data *input = dev->data;

    input->enabled = false;
    if (input->connected) {
        usb_osal_timer_stop(input->int_timer);
    }

}

static void usbh_hid_input_register_notify(const struct device *dev, input_notify_t notify)
{
    struct usbh_hid_input_data *input = dev->data;

    LOG_DBG("register notify %p", notify);

    input->notify = notify;
}

static void usbh_hid_input_unregister_notify(const struct device *dev, input_notify_t notify)
{
    struct usbh_hid_input_data *input = dev->data;

    LOG_DBG("unregister notify %p", notify);

    input->notify = NULL;
}

static struct input_dev_driver_api  usbh_hid_api = {
    .enable  = usbh_hid_input_enable,
    .disable = usbh_hid_input_disable,
    .register_notify   = usbh_hid_input_register_notify,
    .unregister_notify = usbh_hid_input_unregister_notify,
};

void usbh_hid_run(struct usbh_hid *hid_class)
{
    LOG_INF("hid class plug in\r\n");
    const struct device *dev = DEVICE_DT_GET(HIDINPUT_NODE);
    hid_input_data.hid = hid_class;
    _usbh_hid_input_probe(dev, hid_class);
}

void usbh_hid_stop(struct usbh_hid *hid_class)
{
    (void)hid_class;
    const struct device *dev = DEVICE_DT_GET(HIDINPUT_NODE);
    LOG_INF("hid class plug out\r\n");
    _usbh_hid_input_exit(dev);
}
DEVICE_DT_DEFINE(HIDINPUT_NODE,
            &hid_input_usbh_init, NULL,
            &hid_input_data, NULL,
            PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
            &usbh_hid_api);
#endif