/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt timer APIs.
 */

#ifndef __BT_TIMER_H__
#define __BT_TIMER_H__

#include "bt_types.h"

typedef uint32_t bt_timer_handle_t;

typedef void (*bt_timer_expired_callback_t)(bt_timer_handle_t handle, void* user_data);

void bt_timer_init(void);

bt_timer_handle_t bt_timer_create(bt_timer_expired_callback_t cb, void *user_data);

void bt_timer_start(bt_timer_handle_t handle, uint32_t duration, bool period);

void bt_timer_stop(bt_timer_handle_t handle);

bool bt_timer_is_exist(bt_timer_handle_t handle);

uint32_t bt_timer_get_next_expired_time(void);

void bt_timer_destroy(bt_timer_handle_t handle);


#endif /*__BT_TIMER_H__ */

