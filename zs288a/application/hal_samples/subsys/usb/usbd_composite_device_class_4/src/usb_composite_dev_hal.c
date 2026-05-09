#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include "usbd_core.h"
#include "usbd_audio.h"

#include "usb_composite_dev_desc.h"
#include "usb_composite_dev_hal.h"
#include "usb_msc_hal.h"
#include "usb_cdc_hal.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_dev_hal, LOG_LEVEL);

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

static u8_t usb_dev_state;
bool usb_dev_status_configured(void)
{
    return usb_dev_state & USB_DEV_CONFIGURED;
}

static void usb_event_handler(uint8_t busid, uint8_t event)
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
        usb_dev_state |= USB_DEV_CONFIGURED;
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

void usb_composite_dev_init(uint8_t busid, uintptr_t reg_base)
{
    // register composite device descriptor
    usbd_desc_register(busid, audio_v1_descriptor);

    // uac
    usb_audio_dev_init(busid);

    // hid
    usb_hid_dev_init(busid);

    // msc
    usb_msc_dev_init(busid);

    // cdc
    cdc_acm_init(busid);
    usb_dev_state |= USB_DEV_ENABLED;

    usbd_initialize(busid, reg_base, usb_event_handler);
}

int uac_hal_init(uac_event_cb_t cb)
{
    usb_composite_dev_init(0, USB_REG_BASE);
    return 0;
}

int uac_hal_deinit(void)
{
    usb_dev_state = 0;
    usbd_deinitialize(0);
    return 0;
}
