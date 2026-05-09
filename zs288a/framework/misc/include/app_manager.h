/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file app manager interface 
 */

#ifndef __APP_MANGER_H__
#define __APP_MANGER_H__
#include <stdint.h>
#include <stdbool.h>
/**
 * @brief system APIs
 * @defgroup system_apis system APIs
 * @{
 * @}
 */

/**
 * @defgroup app_manager_apis App manager APIs
 * @ingroup system_apis
 * @{
 */

/** @def APP_ID_ILLEGAL
 *
 *  @brief illegal app id
 *
 *  @details this can used as illegal app id
 */
#define APP_ID_ILLEGAL     NULL

/* app entry structure */
struct app_entry_t
{
	/** app name */
	char * name;
	/** pointer of app stack  */
	char * stack;
	/** sizeof of app stack  */
	uint16_t stack_size;
	/** priority of app */
	uint8_t priority;
	/** attribute of app */
	uint8_t attribute;
	/** parama1 of app */
	void * p1;
	/** parama2 of app */
	void * p2;
	/** parama3 of app */
	void * p3;
	/** main thread loop of app */
	void (*thread_loop)(void * parama1,void * parama2,void * parama3);
};

/**
 * @brief app manager init funcion
 *
 * This routine calls init app manager ,called by main
 *
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool app_manager_init(void);

/**
 * @brief Statically define and initialize app entry for app.
 *
 * The App entry define statically,
 *
 * Each app must define the app entry info so that the system wants
 * to start app to knoe the corresponding information
 *
 * @param app_name Name of the app.
 * @param app_stack stack of app used.
 * @param app_stack_size stack size of app uded.
 * @param app_priority priority of app .
 * @param app_attribute attribue of app .
 * @param parama1 paramal of app .
 * @param parama2 parama2 of app .
 * @param parama3 parama3 of app .
 * @param fn main thread loop of app .
 */
#ifdef CONFIG_SIMULATOR
#define APP_DEFINE(app_name, app_stack,app_stack_size, app_priority,\
		parama1,parama2,parama3, fn)
#else
#define APP_DEFINE(app_name, app_stack,app_stack_size, app_priority,\
		parama1,parama2,parama3, fn)	\
        const struct app_entry_t __app_entry_##app_name	\
		__attribute__((__section__(".app_entry")))= {	\
		.name = #app_name,					\
		.stack = app_stack,					\
		.stack_size = app_stack_size,		\
		.priority = app_priority,		    \
		.p1 = parama1,                      \
		.p2 = parama2,                      \
        .p3 = parama3,                      \
		.thread_loop = fn,                   \
	}
#endif
/**
 * @brief Get app tid accord app name
 *
 * This routine calls if app is not actived ,return NULL ,
 * if the target app is actived ,return the target app thread Id
 *
 * @param app_name name of target app.
 *
 * @return Thread ID of target thread.
 */

void * app_manager_get_apptid(char * app_name);

/**
 * @brief Make target App actived
 *
 * This routine calls if the target app is already actived , return true Direct
 * if the app not actived ,actived the target app,
 * if current actived app not the target app ,we first exit current actived app.
 *
 * @param app_name name of target app.
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool app_manager_active_app(char * app_name);

/**
 * @brief app thread exit
 *
 * This routine called by app ,when app received exit message
 * we must call app thread exit to clear app info
 *
 * @param app_name name of target app.
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool app_manager_thread_exit(char * app_name);

/**
 * @brief Make target App exit
 *
 * This routine calls if the target app is actived , we exit this target app
 *
 *
 * @param app_name name of target app.
 * exiting this application.
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool app_manager_exit_app(char * app_name);

/**
 * INTERNAL_HIDDEN @endcond
 */
/**
 * @} end defgroup app_manager_apis
 */
#endif