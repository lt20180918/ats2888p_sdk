/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt porting inner headfile(only use in bluetooth).
*/

#ifndef __BT_MANAGER__TIMER_H__
#define __BT_MANAGER__TIMER_H__

#include <stdbool.h>
#include <stdint.h>


typedef unsigned int            bt_manager_timer_id_t;

typedef void (*bt_manager_timer_proc_t)(void* param, bt_manager_timer_id_t timer_id);

int bt_manager_timer_module_init(void);
int bt_manager_timer_module_deinit(void);


/**
 * @brief Initialize a timer.
 *
 * This routine initializes a timer.
 *
 * @param timer_proc   Function to invoke each time the timer expires.
 * @param param   Argument that need by expiry function.
 *
 * @return timer ID
 */
bt_manager_timer_id_t bt_manager_timer_create(bt_manager_timer_proc_t timer_proc, void* param);


/**
 * @brief Deinitialize a timer.
 *
 * @param timer_id  Timer indentity.
 *
 * @return success: true,  failure: false
 */
bool bt_manager_timer_delete(bt_manager_timer_id_t timer_id);

/**
 * @brief Start a hrtimer.
 *
 * This routine starts a hrtimer.
 *
 * @param timer_id  Timer indentity.
 * @param duration  Initial timer duration (in ms).
 * @param period if Timer period (in ms).
 *
 * @return success: true,  failure: false
 */
bool bt_manager_timer_start(bt_manager_timer_id_t timer_id, uint32_t duration, uint32_t period);


/**
 * @brief Stop a timer.
 *
 * This routine stops a running timer.
 *
 * @param timer_id     timer indentity.
 *
 * @return success: true,  failure: false
 */

bool bt_manager_timer_stop(bt_manager_timer_id_t timer_id);


/**
 * @brief restart a timer.
 *
 * This routine restart a timer. The timer must be initialized.
 *
 * @param timer_id    timer indentity.
 *
 * @return success: true,  failure: false
 */

bool bt_manager_timer_restart(bt_manager_timer_id_t timer_id, uint32_t duration, uint32_t period);


/**
 * @brief start a timer one time.
 *
 * This routine restart a timer one time. The timer must be initialized.
 *
 * @param timer_id    timer indentity.
 *
 * @return success: true,  failure: false
 */
bool bt_manager_timer_submit(bt_manager_timer_id_t timer_id, uint32_t duration);

/**
 * @brief create a timer oneshot.
 *
 * This routine create oneshot timer, destroy timer after timer expires..
 *
 * @param delay_ms  Initial timer delay time (in ms).
 * @param delay_proc   Function to invoke when the timer expires.
 * @param param   Argument that need by expiry function.
 *
 * @return timer ID
 */
bt_manager_timer_id_t bt_manager_timer_oneshot(uint32_t delay_ms, bt_manager_timer_proc_t delay_proc, void* param);



bool bt_manager_timer_is_running(bt_manager_timer_id_t timer_id);


#endif
