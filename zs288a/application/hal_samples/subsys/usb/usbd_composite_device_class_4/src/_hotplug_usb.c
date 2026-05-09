/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <drivers/usb/usb_hotplug.h>

#include "usbd_core.h"
#include "usbh_core.h"
#include "usbh_msc.h"
#include "_hotplug_manager.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(_hotplug_usb, LOG_LEVEL_INF);

#define USB_HOTPLUG_NONE    0
/* host mode: peripheral device connected */
#define USB_HOTPLUG_A_IN    1
/* host mode: peripheral device disconnected */
#define USB_HOTPLUG_A_OUT   2
/* device mode: connected to host */
#define USB_HOTPLUG_B_IN    3
/* device mode: disconnected from host */
#define USB_HOTPLUG_B_OUT   4
/* device mode: connected to charger */
#define USB_HOTPLUG_C_IN    5
/* device mode: disconnected from charger */
#define USB_HOTPLUG_C_OUT   6
/* usb hotplug suspend: stop detection */
#define USB_HOTPLUG_SUSPEND 7

#if CONFIG_LOG
static char *state_string[] = {"undefined",    "b_idle",    "b_srp_init", "b_peripheral",
                               "b_wait_acon",  "b_host",    "a_idle",     "a_wait_vrise",
                               "a_wait_bcon",  "a_host",    "a_suspend",  "a_peripheral",
                               "a_wait_vfall", "a_vbus_err"};
#endif

typedef struct {
    uint8_t usb_hotplug_state;
    uint8_t otg_state;
#ifdef CONFIG_CHERRYUSB_DEVICE
    uint16_t usb_connect_count;
    uint8_t keep_in_b_idle;
    uint8_t otg_b_peripheral_exiting;
#endif /* CONFIG_CHERRYUSB_DEVICE */
#if (CONFIG_CHERRYUSB_HOST && USB_HOST_DTS_SELECT_HOTPLUG)
    uint8_t otg_a_wait_bcon_count;
    uint8_t otg_a_idle_count;
    uint8_t otg_a_wait_bcon_state;
    uint8_t otg_a_host_exiting;
    uint8_t otg_a_hotplug_state;
#endif
} usb_hotplug_status;

usb_hotplug_status usb_hotplug_msg[USB_CONTROLLER_NUM];

#define CONFIG_MONITOR_PERIOD (100)

#ifdef CONFIG_CHERRYUSB_DEVICE
/* distinguish pc/charger: nearly 10s */
#define USB_CONNECT_COUNT_MAX (10000 / CONFIG_MONITOR_PERIOD)

/* optimize: if no_plugin */
#define KEEP_IN_B_IDLE_RETRY 10
#endif /* CONFIG_CHERRYUSB_DEVICE */

#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)

/* The hardware is not yet configured */
#define OTG_A_WAIT_BCON_NOT_CONFIG 0

/* The hardware is being initialized */
#define OTG_A_WAIT_BCON_CONFIG 1

/* timeout: nearly 5s */
#define OTG_A_WAIT_BCON_MAX (5000 / CONFIG_MONITOR_PERIOD)

/* timeout: nearly 4s */
#define OTG_A_IDLE_MAX (4000 / CONFIG_MONITOR_PERIOD)

/* timeout: nearly 0.3s */
#define OTG_EXIT_A_HOST_MAX (300 / CONFIG_MONITOR_PERIOD)

#endif /* CONFIG_CHERRYUSB_HOST */

extern int usb_phy_enter_b_idle(void);

uint8_t usb_hotplug_get_otgstate(uint8_t busid)
{
    return usb_hotplug_msg[busid].otg_state;
}

static int usb_hotplug_dpdm_switch(bool host_mode)
{
    return 0;
}

static void _usb_hotplug_status_cb(uint8_t busid, enum usbd_event_type status, u8_t *param)
{
    switch (status) {
    case USBD_EVENT_RESET:
        LOG_INF("USB reset detected");
        break;
    case USBD_EVENT_SOF:
        LOG_INF("USB sof detected");
        usbd_hotplug_detect_deinit(busid);
        break;

    default:
        break;
    }
}

static const struct usbd_cfg_data _usb_hotplug_config = {
    .cb_usb_status = _usb_hotplug_status_cb,
};

static inline int usb_hotplug_detect_device(uint8_t busid)
{
    int ret;
    ret = usbd_hotplug_detect_init(busid, (struct usbd_cfg_data *)&_usb_hotplug_config);
    if (ret < 0) {
        LOG_ERR("usb enable fail");
        return ret;
    }

    return 0;
}

#ifdef CONFIG_CHERRYUSB_DEVICE
static inline int usb_hotplug_device_plugin(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_B_IN;

    return 0;
}

static inline int usb_hotplug_device_plugout(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_B_OUT;

    return 0;
}

static inline int usb_hotplug_charger_plugin(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_C_IN;

    return 0;
}

static inline int usb_hotplug_charger_plugout(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_C_OUT;

    return 0;
}
#endif /* CONFIG_CHERRYUSB_DEVICE */

#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
static inline int usb_hotplug_host_plugin(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_A_IN;
    return 0;
}

static inline int usb_hotplug_host_plugout(uint8_t busid)
{
    usb_hotplug_msg[busid].usb_hotplug_state = USB_HOTPLUG_A_OUT;
    return 0;
}

bool usbh_hotplug_plugout_state(uint8_t busid)
{
    return usb_hotplug_msg[busid].otg_a_hotplug_state == USB_HOTPLUG_A_OUT;
}

bool usbh_hotplug_plugin_state(uint8_t busid)
{
    return usb_hotplug_msg[busid].otg_a_hotplug_state == USB_HOTPLUG_A_IN;
}

void usbh_disk_run(const char *diskname, struct usbh_msc *msc_class)
{
    (void)diskname;
    (void)msc_class;
}

void usbh_disk_stop(const char *diskname, struct usbh_msc *msc_class)
{
    (void)diskname;
    usb_hotplug_msg[msc_class->hport->bus->busid].otg_a_hotplug_state = true;
}

bool usbh_get_hotplug_state(uint8_t busid)
{
    return usb_hotplug_msg[busid].otg_a_hotplug_state;
}

void usbh_reset_hotplug_state(uint8_t busid)
{
    usb_hotplug_msg[busid].otg_a_hotplug_state = false;
}

#endif /* CONFIG_CHERRYUSB_HOST*/

static inline uint8_t usb_hotplug_get_vbus(void)
{
#ifdef CONFIG_CHERRYUSB_DEVICE
    return usbd_hotplug_get_vbus();
#else
    return USB_VBUS_LOW; /* Host-only mode: never enter b_idle */
#endif
}

static inline int usb_hotplug_update_state(uint8_t busid)
{
    uint8_t vbus = usb_hotplug_get_vbus();
    bool dc_attached;

    struct device *usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;
#endif
    const struct usb_config *config = usb_aotg_dev->config;

    if (!usb_aotg_dev) {
        USB_LOG_DBG("cannot found Clock control Device!\n");
        return -1;
    }

    LOG_DBG("vbus:%d, otg_state:%d\n", vbus, usb_hotplug_msg[busid].otg_state);

    switch (usb_hotplug_msg[busid].otg_state) {
    case OTG_STATE_B_IDLE:
        if (vbus == USB_VBUS_LOW) {
            usb_hotplug_msg[busid].keep_in_b_idle = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;

            usb_hotplug_charger_plugout(busid);
            break;
        }

        if (usb_hotplug_msg[busid].keep_in_b_idle >= KEEP_IN_B_IDLE_RETRY) {
            break;
        }

        usbd_hotplug_phy_reset(busid);
        usbd_hotplug_phy_enter_b_idle(busid);
#if 1
        k_sleep(K_MSEC(3)); /* necessary */
    repeat:
        dc_attached = usbd_hotplug_phy_attached(config->base);
        for (int i = 0; i < 4; i++) {
            k_busy_wait(1000);
            if (dc_attached != usbd_hotplug_phy_attached(config->base)) {
                LOG_INF("dc_attached: %d, i: %d", dc_attached, i);
                goto repeat;
            }
        }
#else
        dc_attached = true;
#endif
        if (dc_attached) {
            usb_hotplug_msg[busid].keep_in_b_idle = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_B_WAIT_ACON;
            usbd_hotplug_phy_exit_b_idle(busid);
            usb_hotplug_detect_device(busid);
        } else {
            if (++usb_hotplug_msg[busid].keep_in_b_idle >= KEEP_IN_B_IDLE_RETRY) {
                LOG_INF("b_idle");
            }
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
            usbh_hotplug_phy_enter_a_idle(busid);
#endif
            usb_hotplug_charger_plugin(busid);
        }
        break;

    case OTG_STATE_B_WAIT_ACON:
        if (vbus == USB_VBUS_LOW) {
            usb_hotplug_msg[busid].usb_connect_count = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
            /* exit device mode */
            usbd_hotplug_detect_deinit(busid);
            usb_hotplug_charger_plugout(busid);
            break;
        }

        if (usbd_hotplug_phy_connected()) {
            usb_hotplug_msg[busid].usb_connect_count = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_B_PERIPHERAL;
            /* enter device mode */
            usb_hotplug_device_plugin(busid);
            break;
        }

        if (++usb_hotplug_msg[busid].usb_connect_count >= USB_CONNECT_COUNT_MAX) {
            LOG_INF("connected to charger");

            usb_hotplug_msg[busid].keep_in_b_idle = KEEP_IN_B_IDLE_RETRY;
            usb_hotplug_msg[busid].usb_connect_count = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;

            /* exit device mode */
            usbd_hotplug_detect_deinit(busid);
            usb_hotplug_charger_plugin(busid);
            break;
        }
        break;

    case OTG_STATE_B_PERIPHERAL:
        if (usb_hotplug_msg[busid].otg_b_peripheral_exiting) {
            /* wait for exit done */
            if (usbd_hotplug_phy_detached() && !usb_hotplug_handle_status(USB_HOTPLUG_STATUS_GET)) {
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
                usb_hotplug_msg[busid].otg_b_peripheral_exiting = 0;
            }
            break;
        }

        if (vbus == USB_VBUS_LOW) {
            /* exit device mode */
            usb_hotplug_device_plugout(busid);
            usb_hotplug_msg[busid].otg_b_peripheral_exiting = 1;

            /* wait for exit done */
            if (usbd_hotplug_phy_detached() && !usb_hotplug_handle_status(USB_HOTPLUG_STATUS_GET)) {
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
                usb_hotplug_msg[busid].otg_b_peripheral_exiting = 0;
            }
            break;
        }
        break;

#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    case OTG_STATE_A_IDLE:
        if (vbus == USB_VBUS_HIGH) {
            usb_hotplug_msg[busid].otg_a_idle_count = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;
            api->vbus_off(usb_aotg_dev);
            api->dpdm_switch_device(usb_aotg_dev);
            break;
        }

        /* Enable Vbus */
        api->vbus_on(usb_aotg_dev);
        api->dpdm_switch_host(usb_aotg_dev);

        if (usbh_hotplug_phy_attached(config->base)) {
            printk("hc attached\n");
            usb_hotplug_msg[busid].otg_a_idle_count = 0;
            usb_hotplug_msg[busid].otg_state = OTG_STATE_A_WAIT_BCON;
            /* enter host mode */
            usbh_hotplug_init(busid);
            break;
        }

        /* reset Vbus */
        if (++usb_hotplug_msg[busid].otg_a_idle_count >= OTG_A_IDLE_MAX) {
            usb_hotplug_msg[busid].otg_a_idle_count = 0;
            api->vbus_off(usb_aotg_dev);
            api->dpdm_switch_device(usb_aotg_dev);
            break;
        }
        break;

    case OTG_STATE_A_WAIT_BCON:
        if (vbus == USB_VBUS_HIGH) {
            if (++usb_hotplug_msg[busid].otg_a_wait_bcon_count >= OTG_A_WAIT_BCON_MAX) {
                if (usb_hotplug_msg[busid].otg_a_wait_bcon_state == OTG_A_WAIT_BCON_CONFIG) {
                    usbh_hotplug_software_disconnect(busid);
                    api->vbus_off(usb_aotg_dev);
                    api->dpdm_switch_device(usb_aotg_dev);
                    usbh_hotplug_phy_disconnected(busid);
                    usbh_hotplug_deinit(busid);
                    usb_hotplug_msg[busid].otg_a_wait_bcon_state = OTG_A_WAIT_BCON_NOT_CONFIG;
                }
                usb_hotplug_msg[busid].otg_a_wait_bcon_count = 0;
                usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;
                break;
            }
            break;
        }

        if (usb_hotplug_msg[busid].otg_a_wait_bcon_state == OTG_A_WAIT_BCON_CONFIG) {
            if (usbh_hotplug_plugin_state(busid)) {
                usb_hotplug_msg[busid].otg_a_wait_bcon_count = 0;
                usb_hotplug_msg[busid].otg_a_wait_bcon_state = OTG_A_WAIT_BCON_NOT_CONFIG;
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_HOST;
                usb_hotplug_host_plugin(busid);
                usbh_reset_hotplug_state(busid);
                break;
            }

            if (++usb_hotplug_msg[busid].otg_a_wait_bcon_count >= OTG_A_WAIT_BCON_MAX) {
                usbh_hotplug_software_disconnect(busid);
                api->vbus_off(usb_aotg_dev);
                api->dpdm_switch_device(usb_aotg_dev);
                usbh_hotplug_phy_disconnected(busid);
                usbh_hotplug_deinit(busid);
                usb_hotplug_msg[busid].otg_a_wait_bcon_count = 0;
                usb_hotplug_msg[busid].otg_a_wait_bcon_state = OTG_A_WAIT_BCON_NOT_CONFIG;
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
            }
        } else {
            if (usbh_hotplug_phy_connected(busid)) {
                usb_hotplug_msg[busid].otg_a_wait_bcon_count = 0;
                usb_hotplug_msg[busid].otg_a_wait_bcon_state = OTG_A_WAIT_BCON_CONFIG;
                break;
            }

            if (++usb_hotplug_msg[busid].otg_a_wait_bcon_count >= OTG_A_WAIT_BCON_MAX) {
                usb_hotplug_msg[busid].otg_a_wait_bcon_count = 0;
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
            }
        }

        break;

    case OTG_STATE_A_HOST:
        if (vbus == USB_VBUS_HIGH) {
            if (usb_hotplug_msg[busid].otg_a_host_exiting) {
                usbh_hotplug_deinit(busid);
                if (!usb_hotplug_handle_status(USB_HOTPLUG_STATUS_GET)) {
                    usbh_reset_hotplug_state(busid);
                    usb_hotplug_msg[busid].otg_a_host_exiting = 0;
                    usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;
                }
                break;
            }

            if (usbh_hotplug_plugout_state(busid)) {
                /* exit host mode */
                api->vbus_off(usb_aotg_dev);
                api->dpdm_switch_device(usb_aotg_dev);
                usbh_hotplug_phy_disconnected(busid);
                usb_hotplug_msg[busid].usb_connect_count = 0;
                usb_hotplug_msg[busid].otg_a_host_exiting = 1;
                break;
            }

            /* exit host mode */
            usbh_hotplug_software_disconnect(busid);
            usb_hotplug_host_plugout(busid);
            if (++usb_hotplug_msg[busid].usb_connect_count >= OTG_EXIT_A_HOST_MAX) {
                api->vbus_off(usb_aotg_dev);
                api->dpdm_switch_device(usb_aotg_dev);
                usbh_hotplug_phy_disconnected(busid);
                usb_hotplug_msg[busid].usb_connect_count = 0;
                usb_hotplug_msg[busid].otg_a_host_exiting = 1;
                break;
            }

            break;
        }

        /* handle disconnect and connnect quickly */
        if (usb_hotplug_msg[busid].otg_a_host_exiting) {
            usbh_hotplug_deinit(busid);
            if (!usb_hotplug_handle_status(USB_HOTPLUG_STATUS_GET)) {
                usbh_reset_hotplug_state(busid);
                usb_hotplug_msg[busid].otg_a_host_exiting = 0;
                usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
            }
            break;
        }

        if (usbh_hotplug_plugout_state(busid)) {
            /* exit host mode */
            api->vbus_off(usb_aotg_dev);
            api->dpdm_switch_device(usb_aotg_dev);
            usbh_hotplug_phy_disconnected(busid);
            usb_hotplug_host_plugout(busid);
            usb_hotplug_msg[busid].otg_a_host_exiting = 1;
            break;
        }
        break;
#else
    case OTG_STATE_A_IDLE:
        if (vbus == USB_VBUS_HIGH) {
            // dvfs_set_level(int level_id, const char * user_info);
            usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;
            break;
        }
        break;
#endif

    default:
        break;
    }

    return 0;
}

static int usb_hotplug_loop(uint8_t busid)
{
    enum usb_otg_state old_state = usb_hotplug_msg[busid].otg_state;

    usb_hotplug_update_state(busid);

    if (usb_hotplug_msg[busid].otg_state == old_state) {
        return 0;
    }

    if (usb_hotplug_msg[busid].otg_state != old_state) {
        LOG_INF("otg_status: %s -> %s", state_string[old_state],
                state_string[usb_hotplug_msg[busid].otg_state]);
    }

    switch (usb_hotplug_msg[busid].otg_state) {
    case OTG_STATE_B_IDLE:
        usb_hotplug_dpdm_switch(false);
        break;

    case OTG_STATE_A_IDLE:
        usb_hotplug_dpdm_switch(true);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
        usbh_hotplug_phy_enter_a_idle(busid);
#endif
        break;

    default:
        break;
    }

    return 0;
}

static int hotplug_usb_get_type(void *hotplug_device)
{
    const struct hotplug_device_t *device = (const struct hotplug_device_t *)hotplug_device;
    uint8_t busid = device->inst_index;

    switch (usb_hotplug_msg[busid].usb_hotplug_state) {
    case USB_HOTPLUG_A_IN:
    case USB_HOTPLUG_A_OUT:
        return HOTPLUG_USB_HOST;

    case USB_HOTPLUG_B_IN:
    case USB_HOTPLUG_B_OUT:
        return HOTPLUG_USB_DEVICE;
    }

    /* never */
    return 0;
}

static int hotplug_usb_detect(void *hotplug_device)
{
    const struct hotplug_device_t *device = (const struct hotplug_device_t *)hotplug_device;
    uint8_t busid = device->inst_index;
    uint8_t old_state = usb_hotplug_msg[busid].usb_hotplug_state;

    if (usb_hotplug_msg[busid].usb_hotplug_state == USB_HOTPLUG_SUSPEND) {
        return HOTPLUG_NONE;
    }

    usb_hotplug_loop(busid);

    if (usb_hotplug_msg[busid].usb_hotplug_state == old_state) {
        return HOTPLUG_NONE;
    }

    switch (usb_hotplug_msg[busid].usb_hotplug_state) {
    case USB_HOTPLUG_A_IN:
    case USB_HOTPLUG_B_IN:
        return HOTPLUG_IN;

    case USB_HOTPLUG_A_OUT:
    case USB_HOTPLUG_B_OUT:
        return HOTPLUG_OUT;
    }

    return HOTPLUG_NONE;
}

#if 0
static int hotplug_usb_process(int device_state)
{
	int res = -1;

	LOG_INF("%d", usb_hotplug_msg[busid].usb_hotplug_state);

	switch (usb_hotplug_msg[busid].usb_hotplug_state) {
	case USB_HOTPLUG_A_IN:
#ifdef CONFIG_FS_MANAGER
		res = fs_manager_disk_init("USB:");
#endif
		break;

	case USB_HOTPLUG_A_OUT:
#ifdef CONFIG_FS_MANAGER
		res = fs_manager_disk_uninit("USB:");
#endif
		break;

	case USB_HOTPLUG_B_IN:
	case USB_HOTPLUG_B_OUT:
		res = 0;
		break;

	default:
		break;
	}

	return res;
}
#endif

#ifdef CONFIG_CHERRYUSB_DEVICE
static int hotplug_usb_device_get_state(void *hotplug_device)
{
    const struct hotplug_device_t *device = (const struct hotplug_device_t *)hotplug_device;
    uint8_t busid = device->inst_index;

    if (usb_hotplug_msg[busid].otg_b_peripheral_exiting == 1) {
        return HOTPLUG_OUT;
    }

    if (usb_hotplug_msg[busid].otg_state == OTG_STATE_B_PERIPHERAL) {
        return HOTPLUG_IN;
    }

    return HOTPLUG_OUT;
}

static const struct hotplug_device_t hotplug_usb_device = {
    .type = HOTPLUG_USB_DEVICE,
    .inst_index = 0,
    .get_state = hotplug_usb_device_get_state,
    .get_type = hotplug_usb_get_type,
    .hotplug_detect = hotplug_usb_detect,
#if 0
	.fs_process = hotplug_usb_process,
#endif
};

#endif /* CONFIG_CHERRYUSB_DEVICE */

#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
static int hotplug_usb_host_get_state(void *hotplug_device)
{
    const struct hotplug_device_t *device = (const struct hotplug_device_t *)hotplug_device;
    uint8_t busid = device->inst_index;

    if (usb_hotplug_msg[busid].otg_state == OTG_STATE_A_HOST) {
        return HOTPLUG_IN;
    }

    return HOTPLUG_OUT;
}

static const struct hotplug_device_t hotplug_usb_host = {
    .type = HOTPLUG_USB_HOST,
    .get_state = hotplug_usb_host_get_state,
    .get_type = hotplug_usb_get_type,
#if 0
	.fs_process = hotplug_usb_process,
#endif
};
#endif /* CONFIG_CHERRYUSB_HOST */

static inline int usb_hotplug_init(uint8_t busid)
{
    uint8_t vbus = usb_hotplug_get_vbus();
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;
#endif

    if (!usb_aotg_dev) {
        USB_LOG_DBG("cannot found Clock control Device!\n");
        return -1;
    }

#ifdef CONFIG_CHERRYUSB_DEVICE
    /* suspend comes before hotplug and keep_in_b_idle maybe not reset */
    usb_hotplug_msg[busid].keep_in_b_idle = 0;
#endif
    if (vbus == USB_VBUS_HIGH) {
        usb_hotplug_dpdm_switch(false);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
        api->vbus_off(usb_aotg_dev);
        api->dpdm_switch_device(usb_aotg_dev);
#endif
        usb_hotplug_msg[busid].otg_state = OTG_STATE_B_IDLE;
    } else {
        usb_hotplug_dpdm_switch(true);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
        usbh_hotplug_phy_enter_a_idle(busid);
#endif

        usb_hotplug_msg[busid].otg_state = OTG_STATE_A_IDLE;
    }

    LOG_INF("init state: %s", state_string[usb_hotplug_msg[busid].otg_state]);

    /* For a_idle, detect later */
    if (usb_hotplug_msg[busid].otg_state == OTG_STATE_B_IDLE) {
        usb_hotplug_loop(busid);
    }

    return 0;
}

/*
 * Check if USB is attached to charger or host
 */
bool usb_hotplug_device_mode(uint8_t busid)
{
    if ((usb_hotplug_msg[busid].otg_state == OTG_STATE_B_WAIT_ACON) ||
        (usb_hotplug_msg[busid].otg_state == OTG_STATE_B_PERIPHERAL)) {
        return true;
    }

    return false;
}

int hotplug_usb_init(void)
{
    uint8_t busid = 0;

#ifdef CONFIG_CHERRYUSB_DEVICE
    usb_hotplug_init(busid);
    _hotplug_device_register(&hotplug_usb_device);
#endif

#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    usbh_initialize(busid, usb_get_base(busid, USB_HOST));
    _hotplug_device_register(&hotplug_usb_host);
#endif

    return 0;
}
