/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTLOG_H
#define __ACTLOG_H

#include "actlog_frontend.h"

#define ACTLOG_LEVEL_NONE    0
#define ACTLOG_LEVEL_ERROR   1
#define ACTLOG_LEVEL_WARN    2
#define ACTLOG_LEVEL_INFO    3
#define ACTLOG_LEVEL_DEBUG   4
#define ACTLOG_LEVEL_MAX     5

#define ACTLOG_DBG(...) ACTLOG_IMPL(ACTLOG_LEVEL_DEBUG, __VA_ARGS__)
#define ACTLOG_INF(...) ACTLOG_IMPL(ACTLOG_LEVEL_INFO, __VA_ARGS__)
#define ACTLOG_WRN(...) ACTLOG_IMPL(ACTLOG_LEVEL_WARN, __VA_ARGS__)
#define ACTLOG_ERR(...) ACTLOG_IMPL(ACTLOG_LEVEL_ERROR, __VA_ARGS__)

#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT
    #define ACTLOG_IMPL(...)  ACTLOG_COMPACT(__VA_ARGS__)
#else
    #define ACTLOG_IMPL(...)  ACTLOG(__VA_ARGS__)
#endif


int actlog_init(actdbg_backend_t *handle);

/**
 * @brief register output backend
 *
 * @param mode backend output mode, see @act_log_output_mode_e
 * @param callback callback function for output backend
 * @param user_data user-defined data
 *
 * @retval 0 on success else negative code.
 */
int actlog_register_output_backend(uint8_t mode, actdbg_backend_callback_t callback, void *user_data);

/**
 * @brief unregister output backend
 *
 * @param mode backend output mode, see @act_log_output_mode_e
 *
 * @retval 0 on success else negative code.
 */
int actlog_unregister_output_backend(uint8_t mode);

/* The log process thread has the CONFIG_ACTLOG_PRIO, adjust it
 * to a higher priority to increase the chances of being scheduled to handle
 * log message as soon as possible
 */
void actlog_increase_thread_priority(void);

/* The log process thread has the CONFIG_ACTLOG_PRIO, recovery it
 * from a higher priority to normal priority 
 */
void actlog_decrease_thread_priority(void);

#endif //__ACT_LOG_H