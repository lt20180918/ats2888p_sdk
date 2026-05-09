/*
* Copyright (c) 2025 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <drivers/usb/usb_hal.h>

#define USB_HOTPLUG_DETECT_TIMEOUT (1000)

LOG_MODULE_REGISTER(usb_hotplug, LOG_LEVEL_DBG);


static const char * const state_name[] = {
    [USB_HOTPLUG_STATE_INIT]              = "INIT",
    [USB_HOTPLUG_STATE_HOST]              = "HOST",
    [USB_HOTPLUG_STATE_DEVICE]            = "DEVICE",
    [USB_HOTPLUG_STATE_CHARGER]           = "CHARGER",
    [USB_HOTPLUG_STATE_ERROR]             = "ERROR"
};

static void usb_hotplug_detect_work_handler(struct k_work *work);

static usb_hotplug_state_t usb_mode_to_hotplug_state(uint8_t role) {
    usb_hotplug_state_t state;
    switch (role) {
        case USB_MODE_HOST:
            state = USB_HOTPLUG_STATE_HOST;
            break;
        case USB_MODE_DEVICE:
            state = USB_HOTPLUG_STATE_DEVICE;
            break;
        case USB_MODE_CHARGER:
            state = USB_HOTPLUG_STATE_CHARGER;
            break;
        default:
            state = USB_HOTPLUG_STATE_INIT;
            break;
    }
    return state;
}

static usb_mode_t hotplug_state_to_usb_mode(usb_hotplug_state_t state) {
    usb_mode_t mode;
    switch (state) {
        case USB_HOTPLUG_STATE_HOST:
            mode = USB_MODE_HOST;
        break;
        case USB_HOTPLUG_STATE_DEVICE:
            mode = USB_MODE_DEVICE;
        break;
        case USB_HOTPLUG_STATE_CHARGER:
            mode = USB_MODE_CHARGER;
        break;
        default:
            mode = USB_MODE_NONE;
            break;
    }
    return mode;
}

static bool usb_hotplug_state_initialzed(struct usb_hotplug_sm *sm, enum usb_hotplug_state new_state)
{
    bool ret = false;
    struct usb_info *usb = CONTAINER_OF(sm,struct usb_info, sm);
    switch (new_state) {
        case USB_HOTPLUG_STATE_HOST:
            if (usb->host_initialized) {
                ret = true;
            }
            break;
        case USB_HOTPLUG_STATE_DEVICE:
            if (usb->device_initialized) {
                ret = true;
            }
            break;
        default:
            ret = true;
            break;
    }
    return ret;
}

static void notify_callback(struct usb_hotplug_sm *sm, enum usb_hotplug_state state,enum usb_hotplug_conn_state conn_state)
{
    struct usb_info *usb = CONTAINER_OF(sm,struct usb_info, sm);
    if (usb->cb == NULL) {
        return;
    }
    if (state != USB_HOTPLUG_STATE_INIT) {
        usb->cb(usb, hotplug_state_to_usb_mode(state), conn_state);
    }
}

static bool usb_hotplug_change_state(struct usb_hotplug_sm *sm, enum usb_hotplug_state new_state)
{
    struct usb_info *usb = CONTAINER_OF(sm,struct usb_info, sm);
    enum usb_hotplug_state old_state = sm->state;
    int ret = 0;

    if (!usb_hotplug_state_initialzed(sm, new_state)) {
        new_state = USB_HOTPLUG_STATE_INIT;
    }

    if (old_state == new_state) {
        return false;
    }

    LOG_INF("State change: %s -> %s",
           state_name[old_state], state_name[new_state]);

//    sm->detection_in_progress = false;
    sm->detection_start_time = k_uptime_get_32();

    if (usb->dev != NULL) {
        switch (new_state) {
        case USB_HOTPLUG_STATE_HOST:
            usb_board_host_vbus_enable(usb, true);
            usb_board_set_mux(usb,USB_MODE_HOST);
            ret = usb_set_mode(usb->dev, USB_MODE_HOST);
            break;

        case USB_HOTPLUG_STATE_DEVICE:
            usb_board_set_mux(usb,USB_MODE_DEVICE);
            ret = usb_set_mode(usb->dev, USB_MODE_DEVICE);
            usb_board_host_vbus_enable(usb, false);
            break;

        case USB_HOTPLUG_STATE_CHARGER:
            usb_board_set_mux(usb,USB_MODE_CHARGER);
            ret = usb_set_mode(usb->dev, USB_MODE_CHARGER);
            usb_board_host_vbus_enable(usb, false);
            break;

        case USB_HOTPLUG_STATE_INIT:
            ret = usb_set_mode(usb->dev, USB_MODE_NONE);
             usb_board_host_vbus_enable(usb, false);

        case USB_HOTPLUG_STATE_ERROR:
            break;
        default:
            break;
        }
    } else {
        LOG_ERR("USB device not registered");
        ret = -ENODEV;
    }

    if (ret != 0) {
        LOG_ERR("Failed to set mode for state %s: %d", state_name[new_state], ret);
        if (new_state != USB_HOTPLUG_STATE_ERROR) {
            sm->state = USB_HOTPLUG_STATE_ERROR;
            //notify_callback(sm, USB_HOTPLUG_STATE_ERROR, USB_CONN_DISCONNECTED);
        }
        return false;
    }

    sm->state = new_state;
    if (!sm->detection_in_progress) {
        notify_callback(sm, old_state, USB_CONN_DISCONNECTED);
    }
    sm->detection_in_progress = true;
    return true;
}
static void usb_hotplug_process(struct usb_hotplug_sm *sm)
{
    struct usb_info *usb = CONTAINER_OF(sm,struct usb_info, sm);
//    int usb_detect_role;
    enum usb_hotplug_state new_state;

    usb_mode_t detect_mode;

    if (!usb_board_get_role(usb, &detect_mode)) {
        detect_mode = usb_detect_role(usb->dev);
    };

    new_state =usb_mode_to_hotplug_state(detect_mode);

    if (usb_hotplug_change_state(sm, new_state)) {
        return;
    }

    detect_mode = hotplug_state_to_usb_mode(sm->state);
    if (!sm->detection_in_progress) {
        if (!usb_is_connected(usb->dev, detect_mode)) {
            sm->detection_in_progress = true;
            notify_callback(sm, sm->state, USB_CONN_DISCONNECTED);
        }
    }
    else {
        if (usb_is_connected(usb->dev, detect_mode)) {
            sm->detection_in_progress = false;
             notify_callback(sm, sm->state, USB_CONN_CONNECTED);
        } else if (sm->state == USB_HOTPLUG_STATE_DEVICE && \
             (k_uptime_get_32() - sm->detection_start_time > sm->detect_timeout_ms)) {
            usb_hotplug_change_state(sm, USB_HOTPLUG_STATE_CHARGER);
        }
    }
}

static void usb_hotplug_detect_work_handler(struct k_work *work)
{
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct usb_hotplug_sm *sm = CONTAINER_OF(dwork, struct usb_hotplug_sm, detect_work);
//    enum internal_event event;

    if (sm->suspended) {
        return;
    }

//    k_mutex_lock(&sm->lock, K_FOREVER);

    usb_hotplug_process(sm);

//    k_mutex_unlock(&sm->lock);

    k_work_schedule(&sm->detect_work,
                  K_MSEC(sm->poll_interval_ms));
}

int usb_hotplug_sm_init(struct usb_hotplug_sm *sm)
{

    if (sm->initialized) {
        return 0;
    }

    memset(sm, 0, sizeof(*sm));
    sm->initialized = true;
    sm->state = USB_HOTPLUG_STATE_INIT;
    sm->suspended = false;
    sm->detection_in_progress = false;

    if (sm->poll_interval_ms == 0) {
        sm->poll_interval_ms = 200;
    }

    if (sm->detect_timeout_ms == 0) {
        sm->detect_timeout_ms = sm->poll_interval_ms * 5;
    }


//    k_mutex_init(&sm->lock);

    k_work_init_delayable(&sm->detect_work, usb_hotplug_detect_work_handler);
//    k_work_init_delayable(&sm->timeout_work, usb_hotplug_timeout_work_handler);

    LOG_INF("USB hotplug state machine initialized");
    return 0;
}

int usb_hotplug_sm_start(struct usb_hotplug_sm *sm)
{
//    int ret;

    if (!sm) {
        return -EINVAL;
    }
    if (sm->running) {
        return 0;
    }

    k_work_schedule(&sm->detect_work,
                  K_MSEC(sm->poll_interval_ms));

    LOG_INF("USB hotplug state machine started");
    sm->running = true;
    return 0;
}

int usb_hotplug_sm_deinit(struct usb_hotplug_sm *sm)
{
    if (!sm) {
        return -EINVAL;
    }

    k_work_cancel_delayable(&sm->detect_work);

    LOG_INF("USB hotplug state machine deinitialized");
    return 0;
}