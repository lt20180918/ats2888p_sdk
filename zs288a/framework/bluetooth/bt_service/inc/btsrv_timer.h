#ifndef __BTSRV_TIMER_H__
#define __BTSRV_TIMER_H__

#include "bt_timer.h"
#include "bt_status.h"

typedef void (*btsrv_timer_expired_callback_t)(void* user_data);

typedef struct {
	btsrv_timer_expired_callback_t handler;
	void* user_data;
} btsrv_timer_param_t;

bt_timer_handle_t  btsrv_timer_create(btsrv_timer_param_t* param);
bt_status_t btsrv_timer_message_receive_dispatch(void *ptr);

#endif
