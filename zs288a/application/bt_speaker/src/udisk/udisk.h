/*!
 * \file      udisk_app.h
 * \brief     APP header file
 * \details
 * \author    hujunhua
 * \date
 * \copyright Actions
 */

#ifndef _UDISK_APP_H
#define _UDISK_APP_H

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "udisk"
#ifdef SYS_LOG_LEVEL
#undef SYS_LOG_LEVEL
#endif
#define SYS_LOG_LEVEL 4		/* 4, debug */
#include <zephyr/logging/log.h>
#include <autoconf.h>

#include <zephyr.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include <section_overlay.h>

//#include <lib_app_api.h>
#include <thread_timer.h>

#include "msg_manager.h"
#include "mem_manager.h"
//#include "global_mem.h"
#include "tts_manager.h"
#ifdef CONFIG_PROPERTY
#include "property_manager.h"
#endif


#include "app_defines.h"
#include "ui_event.h"
//#include <mass_storage_hal.h>
#include <hotplug_manager.h>
#include <zephyr/usb/class/usb_msc.h>  
#include <usb/composite.h>
#include <zephyr/usb/usb_device.h>
#include <bt_manager.h>
#include "udisk_mass_storage_descriptor.h"

enum UDISK_RUNNING_STATUS
{
    UDISK_STATUS_NULL       = 0x0000,
    UDISK_STATUS_STANDBY    = 0x0001,
    UDISK_STATUS_RUNNING    = 0x0002,
};

#define UDISK_STATUS_ALL  (UDISK_STATUS_STANDBY | UDISK_STATUS_RUNNING)

struct udisk_app_t
{
    struct thread_timer monitor_timer;
    void *monitor_handle;
};

void udisk_input_event_msg_proc(struct app_msg *msg);
void udisk_bt_event_proc(struct app_msg *msg);


#endif  // _UDISK_APP_H
