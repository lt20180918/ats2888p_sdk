/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system event interface
 */

#ifndef _SYS_EVENT_H_
#define _SYS_EVENT_H_

/**
 * @defgroup sys_event_apis App system event Manager APIs
 * @ingroup system_apis
 * @{
 */

int sys_event_notify(uint8_t msg_cmd, char *ptr);


/** sys event type */
typedef enum sys_event
{
    SYS_EVENT_NONE = 0,

    SYS_EVENT_POWER_ON,
    SYS_EVENT_POWER_OFF,
    SYS_EVENT_CHECK_POWER_OFF_CONDITION,

	SYS_EVENT_CHARGE_START,
    SYS_EVENT_CHARGE_FULL,
    SYS_EVENT_BATTERY_LOW,
    SYS_EVENT_BATTERY_CRITICAL,
    SYS_EVENT_DC5V_IN,
    SYS_EVENT_DC5V_OUT,
    SYS_EVENT_EXIT_MINI_CHARGE,

	SYS_EVENT_FACTORY_DEFAULT,

    SYS_EVENT_MIN_VOLUME,
    SYS_EVENT_MAX_VOLUME,
    
	SYS_EVENT_BT_MUSIC_DAE_SWITCH,
    SYS_EVENT_DAE_DEFAULT,
    SYS_EVENT_DAE_CUSTOM1,
    SYS_EVENT_DAE_CUSTOM2,
    SYS_EVENT_DAE_CUSTOM3,
    SYS_EVENT_DAE_CUSTOM4,
    SYS_EVENT_DAE_CUSTOM5,
    SYS_EVENT_DAE_CUSTOM6,
    SYS_EVENT_DAE_CUSTOM7,
    SYS_EVENT_DAE_CUSTOM8,
    SYS_EVENT_DAE_CUSTOM9,
}sys_event_e;


/**
 * @} end defgroup sys_event_apis
 */
#endif

