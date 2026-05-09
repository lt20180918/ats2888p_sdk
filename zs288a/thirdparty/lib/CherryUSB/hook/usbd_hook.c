/*
* Copyright (c) 2025, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbd_hook.h"
#include "usb_osal.h"

static usbd_hook_entry_t *usbd_global_hook_chain[CONFIG_USBDEV_MAX_BUS][USBD_HOOK_MAX] = {{NULL}};

static bool usbd_hook_is_registered(uint8_t busid, usbd_hook_point_t point, const char *name)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX || !name) {
        return false;
    }

    usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];

    while (current) {
        if (strcmp(current->name, name) == 0) {
            return true;
        }
        current = current->next;
    }

    return false;
}

int usbd_hook_register(uint8_t busid, usbd_hook_point_t point, const char *name,
                      usbd_hook_func_t func, void *user_data)
{
    size_t flag;
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX || !func) {
        USB_LOG_ERR("[USBD Hook] Invalid parameters: busid=%d, point=%d\r\n", busid, point);
        return -1;
    }

    flag = usb_osal_enter_critical_section();

    if (usbd_hook_is_registered(busid, point, name)) {
        USB_LOG_ERR("[USBD Hook] Hook '%s' already registered for bus%d point %d\r\n",
                    name ? name : "unnamed", busid, point);
        usb_osal_leave_critical_section(flag);
        return -3;
    }

    usbd_hook_entry_t *entry = malloc(sizeof(usbd_hook_entry_t));
    if (!entry) {
        USB_LOG_ERR("[USBD Hook] Failed to allocate memory\r\n");
        usb_osal_leave_critical_section(flag);
        return -2;
    }

    entry->func = func;
    entry->user_data = user_data;
    entry->enabled = true;
    strncpy(entry->name, name ? name : "unnamed", sizeof(entry->name) - 1);
    entry->name[sizeof(entry->name) - 1] = '\0';

    entry->next = usbd_global_hook_chain[busid][point];
    usbd_global_hook_chain[busid][point] = entry;

    usb_osal_leave_critical_section(flag);
    USB_LOG_INFO("[USBD Hook] Registered '%s' for bus%d point %d\r\n",
                 entry->name, busid, point);
    return 0;
}

int usbd_hook_unregister(uint8_t busid, usbd_hook_point_t point, const char *name)
{
    size_t flag;
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX || !name) {
        return -1;
    }

    usbd_hook_entry_t **current = &usbd_global_hook_chain[busid][point];

    flag = usb_osal_enter_critical_section();
    while (*current) {
        if (strcmp((*current)->name, name) == 0) {
            usbd_hook_entry_t *to_remove = *current;
            *current = (*current)->next;
            free(to_remove);

            USB_LOG_INFO("[USBD Hook] Unregistered '%s' from bus%d point %d\r\n",
                         name, busid, point);
            usb_osal_leave_critical_section(flag);
            return 0;
        }
        current = &(*current)->next;
    }

    usb_osal_leave_critical_section(flag);
    USB_LOG_ERR("[USBD Hook] Hook '%s' not found for bus%d point %d\r\n",
                name, busid, point);
    return -1;
}

void usbd_hook_execute(uint8_t busid, usbd_hook_point_t point, usbd_hook_context_t *ctx)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX) {
        return;
    }

    usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];
    uint32_t executed_count = 0;

    while (current) {
        if (current->enabled && current->func) {
            current->func(ctx, current->user_data);
            executed_count++;

#ifdef CONFIG_USBD_HOOK_DEBUG
            USB_LOG_DBG("[USBD Hook] Executed '%s' for bus%d point %d\r\n",
                        current->name, busid, point);
#endif
        }
        current = current->next;
    }

#ifdef CONFIG_USBD_HOOK_VERBOSE
    if (executed_count > 0) {
        USB_LOG_DBG("[USBD Hook] Executed %d hooks for bus%d point %d\r\n",
                    executed_count, busid, point);
    }
#endif
}

uint32_t usbd_hook_get_count(uint8_t busid, usbd_hook_point_t point)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX) {
        return 0;
    }

    uint32_t count = 0;
    usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];

    while (current) {
        if (current->enabled) {
            count++;
        }
        current = current->next;
    }

    return count;
}

int usbd_hook_enable(uint8_t busid, usbd_hook_point_t point,
                     const char *name, bool enable)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS || point >= USBD_HOOK_MAX || !name) {
        return -1;
    }

    usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];

    while (current) {
        if (strcmp(current->name, name) == 0) {
            current->enabled = enable;
            USB_LOG_INFO("[USBD Hook] %s '%s' for bus%d point %d\r\n",
                         enable ? "Enabled" : "Disabled",
                         name, busid, point);
            return 0;
        }
        current = current->next;
    }

    USB_LOG_ERR("[USBD Hook] Hook '%s' not found for bus%d point %d\r\n",
                name, busid, point);
    return -1;
}

void usbd_hook_cleanup(uint8_t busid)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS) {
        return;
    }

    for (int point = 0; point < USBD_HOOK_MAX; point++) {
        usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];

        while (current) {
            usbd_hook_entry_t *next = current->next;
            free(current);
            current = next;
        }

        usbd_global_hook_chain[busid][point] = NULL;
    }

    USB_LOG_INFO("[USBD Hook] Cleaned up all hooks for bus%d\r\n", busid);
}

#ifdef CONFIG_USBD_HOOK_DEBUG
static const char* usbd_hook_point_name(usbd_hook_point_t point)
{
    switch (point) {
        case USBD_HOOK_RESET:       return "RESET";
        case USBD_HOOK_STD_DEV_REQ: return "STD_DEV_REQ";
        case USBD_HOOK_CLASS_REQ:   return "CLASS_REQ";
        case USBD_HOOK_INTF_REQ:    return "INTF_REQ";
        case USBD_HOOK_VENDOR_REQ:  return "VENDOR_REQ";
        default:                    return "UNKNOWN";
    }
}

void usbd_hook_print_stats(uint8_t busid)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS) {
        return;
    }

    USB_LOG_INFO("[USBD Hook] Statistics for bus%d:\r\n", busid);

    for (int point = 0; point < USBD_HOOK_MAX; point++) {
        uint32_t total_count = 0;
        uint32_t enabled_count = 0;

        usbd_hook_entry_t *current = usbd_global_hook_chain[busid][point];
        while (current) {
            total_count++;
            if (current->enabled) {
                enabled_count++;
            }
            current = current->next;
        }

        if (total_count > 0) {
            USB_LOG_INFO("  %s: %d total, %d enabled\r\n",
                         usbd_hook_point_name(point), total_count, enabled_count);
        }
    }
}
#endif