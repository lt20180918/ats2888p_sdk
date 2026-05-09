/*
 * Copyright (c) 2022 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app ui define
 */

#ifndef UI_EVENT_H
#define UI_EVENT_H

#include <msg_manager.h>


typedef enum ui_event{
	UI_EVENT_NONE = 0,

	UI_EVENT_POWER_ON,
	UI_EVENT_POWER_OFF,
}ui_event_e;

#endif
